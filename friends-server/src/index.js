// Ember friends and chat service.
//
// One Durable Object ("hub") keeps everything in its SQLite storage: accounts, sessions,
// friend requests, friendships, blocks and chat messages. Ember polls it over HTTPS.
//
// Who can use it:
//  - Microsoft accounts prove they own their Minecraft profile the same way a Minecraft server
//    checks a player: Ember asks Mojang's session server to "join" a random server id, and this
//    service asks Mojang's hasJoined whether that profile did. No Minecraft or Microsoft token is
//    ever sent here. Demo accounts have no Minecraft profile, so they can't sign in.
//  - Offline accounts are only offered by Ember after its ownership check on the PC. The service
//    can't check that, so offline accounts get a name with a number (Name#1234) and are never
//    shown as verified, so they can't pass for a Microsoft account.
//  - Email accounts sign in with a 6-digit code sent to their address, then pick a name of their
//    own. Email addresses are never stored: only a salted hash, to find the account again.
//    Codes go out through Brevo's email API (BREVO_API_KEY secret, MAIL_FROM sender address).

import { DurableObject } from "cloudflare:workers";

const NAME_RE = /^[A-Za-z0-9_]{3,16}$/;
const ADDRESS_RE = /^[A-Za-z0-9.-]{1,253}(:[0-9]{1,5})?$/;
const MAX_TEXT = 500;
const MAX_STATUS = 60;
const MAX_BODY = 4096;
const ONLINE_MS = 90_000;
const MESSAGE_KEEP_MS = 30 * 24 * 3600_000;
const SESSION_KEEP_MS = 60 * 24 * 3600_000;
const CHALLENGE_MS = 5 * 60_000;
const MAX_FRIENDS = 200;
const EMAIL_RE = /^[^\s@]{1,64}@[^\s@]{1,190}\.[^\s@]{2,63}$/;
const CODE_MS = 10 * 60_000;
const CODE_TRIES = 5;

export default {
  async fetch(request, env) {
    const url = new URL(request.url);
    if (url.pathname === "/" || url.pathname === "/health")
      return new Response("Ember friends service is running.\n", { headers: { "content-type": "text/plain" } });
    if (!url.pathname.startsWith("/v1/")) return json({ error: "not_found" }, 404);
    const hub = env.HUB.get(env.HUB.idFromName("hub"));
    return hub.fetch(request);
  },
};

function json(body, status = 200) {
  return new Response(JSON.stringify(body), {
    status,
    headers: { "content-type": "application/json", "cache-control": "no-store" },
  });
}

class ApiError extends Error {
  constructor(code, status = 400) {
    super(code);
    this.code = code;
    this.status = status;
  }
}

function hex(bytes) {
  return [...bytes].map((b) => b.toString(16).padStart(2, "0")).join("");
}

function randomHex(n) {
  const b = new Uint8Array(n);
  crypto.getRandomValues(b);
  return hex(b);
}

async function sha256(text) {
  return hex(new Uint8Array(await crypto.subtle.digest("SHA-256", new TextEncoder().encode(text))));
}

function str(v, max) {
  return typeof v === "string" && v.length <= max ? v : null;
}

export class Hub extends DurableObject {
  constructor(ctx, env) {
    super(ctx, env);
    this.env = env;
    this.sql = ctx.storage.sql;
    this.limits = new Map();
    this.sql.exec(`
      CREATE TABLE IF NOT EXISTS users (
        id TEXT PRIMARY KEY, kind TEXT NOT NULL, name TEXT NOT NULL, tag TEXT,
        secret_hash TEXT, created INTEGER NOT NULL, last_seen INTEGER NOT NULL DEFAULT 0, status TEXT NOT NULL DEFAULT '');
      CREATE INDEX IF NOT EXISTS users_name ON users(kind, name COLLATE NOCASE);
      CREATE TABLE IF NOT EXISTS sessions (token_hash TEXT PRIMARY KEY, user_id TEXT NOT NULL, last_used INTEGER NOT NULL);
      CREATE TABLE IF NOT EXISTS challenges (server_id TEXT PRIMARY KEY, created INTEGER NOT NULL);
      CREATE TABLE IF NOT EXISTS friends (a TEXT NOT NULL, b TEXT NOT NULL, since INTEGER NOT NULL, PRIMARY KEY (a, b));
      CREATE TABLE IF NOT EXISTS requests (from_id TEXT NOT NULL, to_id TEXT NOT NULL, created INTEGER NOT NULL, PRIMARY KEY (from_id, to_id));
      CREATE TABLE IF NOT EXISTS blocks (blocker TEXT NOT NULL, blocked TEXT NOT NULL, PRIMARY KEY (blocker, blocked));
      CREATE TABLE IF NOT EXISTS messages (
        id INTEGER PRIMARY KEY AUTOINCREMENT, from_id TEXT NOT NULL, to_id TEXT NOT NULL,
        text TEXT NOT NULL, invite TEXT, created INTEGER NOT NULL);
      CREATE INDEX IF NOT EXISTS messages_to ON messages(to_id, id);
      CREATE INDEX IF NOT EXISTS messages_from ON messages(from_id, id);
      CREATE TABLE IF NOT EXISTS meta (k TEXT PRIMARY KEY, v TEXT NOT NULL);
      CREATE TABLE IF NOT EXISTS emails (hash TEXT PRIMARY KEY, user_id TEXT NOT NULL);
      CREATE TABLE IF NOT EXISTS email_codes (hash TEXT PRIMARY KEY, code_hash TEXT NOT NULL, created INTEGER NOT NULL, tries INTEGER NOT NULL DEFAULT 0);
      CREATE TABLE IF NOT EXISTS tickets (ticket_hash TEXT PRIMARY KEY, email_hash TEXT NOT NULL, created INTEGER NOT NULL);
    `);
    const cols = this.all("PRAGMA table_info(users)").map((c) => c.name);
    if (!cols.includes("findable")) this.sql.exec("ALTER TABLE users ADD COLUMN findable INTEGER NOT NULL DEFAULT 1");
    let salt = this.one("SELECT v FROM meta WHERE k = 'email_salt'");
    if (!salt) {
      salt = { v: randomHex(32) };
      this.sql.exec("INSERT INTO meta (k, v) VALUES ('email_salt', ?)", salt.v);
    }
    this.emailSalt = salt.v;
  }

  // ---- helpers -------------------------------------------------------------

  one(query, ...args) {
    const rows = this.sql.exec(query, ...args).toArray();
    return rows.length ? rows[0] : null;
  }

  all(query, ...args) {
    return this.sql.exec(query, ...args).toArray();
  }

  // Simple fixed-window limit kept in memory (there is only one hub).
  limit(key, max, windowMs) {
    const now = Date.now();
    let e = this.limits.get(key);
    if (!e || now - e.start > windowMs) {
      e = { start: now, count: 0 };
      this.limits.set(key, e);
    }
    e.count++;
    if (this.limits.size > 20000) this.limits.clear();
    if (e.count > max) throw new ApiError("slow_down", 429);
  }

  handle(u) {
    return u.kind === "offline" ? `${u.name}#${u.tag}` : u.name;
  }

  publicUser(u, now) {
    return {
      id: u.id,
      handle: this.handle(u),
      verified: u.kind === "ms",
      online: now - u.last_seen < ONLINE_MS,
      status: now - u.last_seen < ONLINE_MS ? u.status : "",
    };
  }

  pair(x, y) {
    return x < y ? [x, y] : [y, x];
  }

  areFriends(x, y) {
    const [a, b] = this.pair(x, y);
    return !!this.one("SELECT 1 AS ok FROM friends WHERE a = ? AND b = ?", a, b);
  }

  blockedEitherWay(x, y) {
    return !!this.one(
      "SELECT 1 AS ok FROM blocks WHERE (blocker = ? AND blocked = ?) OR (blocker = ? AND blocked = ?)", x, y, y, x);
  }

  async newSession(userId) {
    const token = randomHex(32);
    this.sql.exec("INSERT INTO sessions (token_hash, user_id, last_used) VALUES (?, ?, ?)", await sha256(token), userId, Date.now());
    return token;
  }

  async authed(request) {
    const h = request.headers.get("authorization") || "";
    const m = /^Bearer ([0-9a-f]{64})$/.exec(h);
    if (!m) throw new ApiError("sign_in_needed", 401);
    const hash = await sha256(m[1]);
    const s = this.one("SELECT user_id FROM sessions WHERE token_hash = ?", hash);
    if (!s) throw new ApiError("sign_in_needed", 401);
    const u = this.one("SELECT * FROM users WHERE id = ?", s.user_id);
    if (!u) throw new ApiError("sign_in_needed", 401);
    const now = Date.now();
    this.sql.exec("UPDATE sessions SET last_used = ? WHERE token_hash = ?", now, hash);
    this.sql.exec("UPDATE users SET last_seen = ? WHERE id = ?", now, u.id);
    u.last_seen = now;
    return u;
  }

  target(body, me) {
    const id = str(body.id, 80);
    if (!id || id === me.id) throw new ApiError("not_found", 404);
    const u = this.one("SELECT * FROM users WHERE id = ?", id);
    if (!u) throw new ApiError("not_found", 404);
    return u;
  }

  prune() {
    const now = Date.now();
    this.sql.exec("DELETE FROM messages WHERE created < ?", now - MESSAGE_KEEP_MS);
    this.sql.exec("DELETE FROM challenges WHERE created < ?", now - CHALLENGE_MS);
    this.sql.exec("DELETE FROM sessions WHERE last_used < ?", now - SESSION_KEEP_MS);
    this.sql.exec("DELETE FROM email_codes WHERE created < ?", now - CODE_MS);
    this.sql.exec("DELETE FROM tickets WHERE created < ?", now - CODE_MS);
  }

  // ---- routing -------------------------------------------------------------

  async fetch(request) {
    try {
      const url = new URL(request.url);
      const ip = request.headers.get("cf-connecting-ip") || "local";
      this.limit("ip:" + ip, 600, 60_000);
      let body = {};
      if (request.method === "POST") {
        const raw = await request.text();
        if (raw.length > MAX_BODY) throw new ApiError("too_big", 413);
        try {
          body = raw ? JSON.parse(raw) : {};
        } catch {
          throw new ApiError("bad_json");
        }
        if (typeof body !== "object" || body === null || Array.isArray(body)) throw new ApiError("bad_json");
      }
      const route = request.method + " " + url.pathname;
      switch (route) {
        case "POST /v1/ms/challenge":
          return this.msChallenge(ip);
        case "POST /v1/ms/login":
          return await this.msLogin(body, ip);
        case "POST /v1/offline/register":
          return await this.offlineRegister(body, ip);
        case "POST /v1/offline/login":
          return await this.offlineLogin(body, ip);
        case "POST /v1/email/start":
          return await this.emailStart(body, ip);
        case "POST /v1/email/verify":
          return await this.emailVerify(body, ip);
        case "POST /v1/email/name":
          return await this.emailName(body, ip);
      }
      const me = await this.authed(request);
      switch (route) {
        case "GET /v1/state":
          return this.state(me, url);
        case "POST /v1/presence":
          return this.presence(me, body);
        case "POST /v1/friends/request":
          return this.request(me, body);
        case "POST /v1/friends/accept":
          return this.accept(me, body);
        case "POST /v1/friends/decline":
          return this.decline(me, body);
        case "POST /v1/friends/cancel":
          return this.cancel(me, body);
        case "POST /v1/friends/remove":
          return this.remove(me, body);
        case "POST /v1/friends/block":
          return this.block(me, body);
        case "POST /v1/friends/unblock":
          return this.unblock(me, body);
        case "POST /v1/messages":
          return this.message(me, body);
        case "POST /v1/messages/all":
          return this.messageAll(me, body);
        case "POST /v1/logout":
          return await this.logout(request);
        case "POST /v1/account/delete":
          return this.deleteAccount(me);
        case "GET /v1/users/search":
          return this.search(me, url);
        case "POST /v1/account/findable":
          return this.findable(me, body);
      }
      throw new ApiError("not_found", 404);
    } catch (e) {
      if (e instanceof ApiError) return json({ error: e.code }, e.status);
      console.error(e);
      return json({ error: "server_error" }, 500);
    }
  }

  // ---- sign-in -------------------------------------------------------------

  msChallenge(ip) {
    this.limit("challenge:" + ip, 20, 60_000);
    const serverId = randomHex(20);
    this.sql.exec("INSERT INTO challenges (server_id, created) VALUES (?, ?)", serverId, Date.now());
    return json({ serverId });
  }

  async msLogin(body, ip) {
    this.limit("login:" + ip, 20, 60_000);
    const name = str(body.name, 16);
    const serverId = str(body.serverId, 40);
    if (!name || !NAME_RE.test(name) || !serverId) throw new ApiError("bad_request");
    const c = this.one("SELECT created FROM challenges WHERE server_id = ?", serverId);
    if (!c || Date.now() - c.created > CHALLENGE_MS) throw new ApiError("challenge_expired", 401);
    this.sql.exec("DELETE FROM challenges WHERE server_id = ?", serverId);

    const check = new URL(this.env.MOJANG_SESSION_URL);
    check.searchParams.set("username", name);
    check.searchParams.set("serverId", serverId);
    const res = await fetch(check, { headers: { "user-agent": "ember-friends" } });
    if (res.status !== 200) throw new ApiError("not_verified", 401);
    const profile = await res.json();
    if (!profile || typeof profile.id !== "string" || typeof profile.name !== "string" || !NAME_RE.test(profile.name))
      throw new ApiError("not_verified", 401);

    const id = "ms:" + profile.id.toLowerCase();
    const now = Date.now();
    if (this.one("SELECT 1 AS ok FROM users WHERE id = ?", id))
      this.sql.exec("UPDATE users SET name = ?, last_seen = ? WHERE id = ?", profile.name, now, id);
    else
      this.sql.exec("INSERT INTO users (id, kind, name, created, last_seen) VALUES (?, 'ms', ?, ?, ?)", id, profile.name, now, now);
    const token = await this.newSession(id);
    return json({ token, id, handle: profile.name, verified: true });
  }

  async offlineRegister(body, ip) {
    this.limit("register:" + ip, 5, 3600_000);
    const name = str(body.name, 16);
    if (!name || !NAME_RE.test(name)) throw new ApiError("bad_name");
    let tag = null;
    for (let i = 0; i < 20 && !tag; i++) {
      const t = String(1000 + (crypto.getRandomValues(new Uint16Array(1))[0] % 9000));
      if (!this.one("SELECT 1 AS ok FROM users WHERE kind = 'offline' AND name = ? COLLATE NOCASE AND tag = ?", name, t)) tag = t;
    }
    if (!tag) throw new ApiError("name_full", 409);
    const id = "off:" + randomHex(16);
    const secret = randomHex(32);
    const now = Date.now();
    this.sql.exec(
      "INSERT INTO users (id, kind, name, tag, secret_hash, created, last_seen) VALUES (?, 'offline', ?, ?, ?, ?, ?)",
      id, name, tag, await sha256(secret), now, now);
    const token = await this.newSession(id);
    return json({ token, id, secret, handle: `${name}#${tag}`, verified: false });
  }

  async offlineLogin(body, ip) {
    this.limit("login:" + ip, 20, 60_000);
    const id = str(body.id, 80);
    const secret = str(body.secret, 64);
    if (!id || !secret || !id.startsWith("off:")) throw new ApiError("sign_in_needed", 401);
    const u = this.one("SELECT * FROM users WHERE id = ?", id);
    if (!u || u.secret_hash !== (await sha256(secret))) throw new ApiError("sign_in_needed", 401);
    const token = await this.newSession(id);
    return json({ token, id, handle: this.handle(u), verified: false });
  }

  // ---- email sign-in -------------------------------------------------------

  async emailHash(email) {
    return sha256(this.emailSalt + ":" + email.trim().toLowerCase());
  }

  cleanEmail(v) {
    const e = str(v, 254);
    if (!e || !EMAIL_RE.test(e.trim())) throw new ApiError("bad_email");
    return e.trim();
  }

  async sendCode(email, code) {
    if (this.env.MAIL_DEV === "1") return; // local testing only: the code comes back in the response
    const key = this.env.BREVO_API_KEY;
    const from = this.env.MAIL_FROM;
    if (!key || !from) throw new ApiError("email_not_set_up", 503);
    const res = await fetch("https://api.brevo.com/v3/smtp/email", {
      method: "POST",
      headers: { "api-key": key, "content-type": "application/json", accept: "application/json" },
      body: JSON.stringify({
        sender: { name: "Ember", email: from },
        to: [{ email }],
        subject: `Your Ember sign-in code: ${code}`,
        textContent:
          `Your Ember sign-in code is ${code}\n\nType it into Ember's Friends page. It works for 10 minutes.\n` +
          `If you didn't ask for this, you can ignore this email.\n`,
      }),
    });
    if (!res.ok) {
      console.error("brevo", res.status, (await res.text()).slice(0, 300));
      throw new ApiError("email_failed", 502);
    }
  }

  async emailStart(body, ip) {
    const email = this.cleanEmail(body.email);
    const hash = await this.emailHash(email);
    this.limit("mailip:" + ip, 10, 3600_000);
    this.limit("mail:" + hash, 3, 15 * 60_000);
    const code = String(100000 + (crypto.getRandomValues(new Uint32Array(1))[0] % 900000));
    await this.sendCode(email, code);
    this.sql.exec("INSERT OR REPLACE INTO email_codes (hash, code_hash, created, tries) VALUES (?, ?, ?, 0)",
      hash, await sha256(hash + ":" + code), Date.now());
    return json(this.env.MAIL_DEV === "1" ? { ok: true, devCode: code } : { ok: true });
  }

  async emailVerify(body, ip) {
    this.limit("verify:" + ip, 30, 60_000);
    const email = this.cleanEmail(body.email);
    const code = str(body.code, 12);
    const hash = await this.emailHash(email);
    const row = this.one("SELECT * FROM email_codes WHERE hash = ?", hash);
    if (!row || Date.now() - row.created > CODE_MS) throw new ApiError("code_expired", 401);
    if (row.tries >= CODE_TRIES) {
      this.sql.exec("DELETE FROM email_codes WHERE hash = ?", hash);
      throw new ApiError("code_expired", 401);
    }
    if (!code || (await sha256(hash + ":" + code.trim())) !== row.code_hash) {
      this.sql.exec("UPDATE email_codes SET tries = tries + 1 WHERE hash = ?", hash);
      throw new ApiError("wrong_code", 401);
    }
    this.sql.exec("DELETE FROM email_codes WHERE hash = ?", hash);
    const link = this.one("SELECT user_id FROM emails WHERE hash = ?", hash);
    const u = link && this.one("SELECT * FROM users WHERE id = ?", link.user_id);
    if (u) {
      const token = await this.newSession(u.id);
      return json({ token, id: u.id, handle: this.handle(u), verified: false });
    }
    // New address: it still needs a name. The ticket proves the code was right.
    const ticket = randomHex(32);
    this.sql.exec("INSERT INTO tickets (ticket_hash, email_hash, created) VALUES (?, ?, ?)", await sha256(ticket), hash, Date.now());
    return json({ needName: true, ticket });
  }

  nameTaken(name) {
    return !!this.one("SELECT 1 AS ok FROM users WHERE kind IN ('email', 'ms') AND name = ? COLLATE NOCASE", name);
  }

  async emailName(body, ip) {
    this.limit("emailname:" + ip, 10, 3600_000);
    const ticket = str(body.ticket, 64);
    const name = str(body.name, 16);
    if (!ticket) throw new ApiError("code_expired", 401);
    const th = await sha256(ticket);
    const t = this.one("SELECT * FROM tickets WHERE ticket_hash = ?", th);
    if (!t || Date.now() - t.created > CODE_MS) throw new ApiError("code_expired", 401);
    if (!name || !NAME_RE.test(name)) throw new ApiError("bad_name");
    if (this.nameTaken(name)) throw new ApiError("name_taken", 409);
    if (this.one("SELECT 1 AS ok FROM emails WHERE hash = ?", t.email_hash)) throw new ApiError("code_expired", 401);
    const id = "em:" + randomHex(16);
    const now = Date.now();
    this.sql.exec("INSERT INTO users (id, kind, name, created, last_seen) VALUES (?, 'email', ?, ?, ?)", id, name, now, now);
    this.sql.exec("INSERT INTO emails (hash, user_id) VALUES (?, ?)", t.email_hash, id);
    this.sql.exec("DELETE FROM tickets WHERE ticket_hash = ?", th);
    const token = await this.newSession(id);
    return json({ token, id, handle: name, verified: false });
  }

  async logout(request) {
    const m = /^Bearer ([0-9a-f]{64})$/.exec(request.headers.get("authorization") || "");
    if (m) this.sql.exec("DELETE FROM sessions WHERE token_hash = ?", await sha256(m[1]));
    return json({ ok: true });
  }

  deleteAccount(me) {
    for (const q of [
      "DELETE FROM sessions WHERE user_id = ?1",
      "DELETE FROM friends WHERE a = ?1 OR b = ?1",
      "DELETE FROM requests WHERE from_id = ?1 OR to_id = ?1",
      "DELETE FROM blocks WHERE blocker = ?1 OR blocked = ?1",
      "DELETE FROM messages WHERE from_id = ?1 OR to_id = ?1",
      "DELETE FROM emails WHERE user_id = ?1",
      "DELETE FROM users WHERE id = ?1",
    ])
      this.sql.exec(q, me.id);
    return json({ ok: true });
  }

  // ---- state ---------------------------------------------------------------

  state(me, url) {
    if (Math.random() < 0.02) this.prune();
    const now = Date.now();
    const since = Math.max(0, parseInt(url.searchParams.get("since") || "0", 10) || 0);
    const friends = this.all(
      `SELECT u.* FROM friends f JOIN users u ON u.id = CASE WHEN f.a = ?1 THEN f.b ELSE f.a END
       WHERE f.a = ?1 OR f.b = ?1 ORDER BY u.name COLLATE NOCASE`, me.id).map((u) => this.publicUser(u, now));
    const incoming = this.all(
      "SELECT u.* FROM requests r JOIN users u ON u.id = r.from_id WHERE r.to_id = ? ORDER BY r.created", me.id)
      .map((u) => this.publicUser(u, now));
    const outgoing = this.all(
      "SELECT u.* FROM requests r JOIN users u ON u.id = r.to_id WHERE r.from_id = ? ORDER BY r.created", me.id)
      .map((u) => this.publicUser(u, now));
    const blocked = this.all(
      "SELECT u.* FROM blocks b JOIN users u ON u.id = b.blocked WHERE b.blocker = ? ORDER BY u.name COLLATE NOCASE", me.id)
      .map((u) => ({ id: u.id, handle: this.handle(u), verified: u.kind === "ms" }));
    let messages = this.all(
      `SELECT id, from_id AS "from", to_id AS "to", text, invite, created AS at FROM messages
       WHERE (from_id = ?1 OR to_id = ?1) AND id > ?2 ORDER BY id DESC LIMIT 300`, me.id, since).reverse();
    // Hide messages from people you've blocked.
    const blockedIds = new Set(blocked.map((b) => b.id));
    messages = messages.filter((m) => !blockedIds.has(m.from));
    const last = this.one("SELECT MAX(id) AS id FROM messages");
    return json({
      me: { id: me.id, handle: this.handle(me), verified: me.kind === "ms", kind: me.kind, findable: me.findable !== 0 },
      friends, incoming, outgoing, blocked, messages,
      lastId: Math.max(since, last && last.id ? last.id : 0),
    });
  }

  presence(me, body) {
    const status = body.status === undefined ? "" : str(body.status, MAX_STATUS);
    if (status === null) throw new ApiError("bad_request");
    this.sql.exec("UPDATE users SET status = ? WHERE id = ?", status, me.id);
    return json({ ok: true });
  }

  // ---- friends -------------------------------------------------------------

  findByHandle(text) {
    const h = str(text, 21);
    if (!h) return null;
    const m = /^([A-Za-z0-9_]{3,16})#([0-9]{4})$/.exec(h.trim());
    if (m) return this.one("SELECT * FROM users WHERE kind = 'offline' AND name = ? COLLATE NOCASE AND tag = ?", m[1], m[2]);
    if (!NAME_RE.test(h.trim())) return null;
    return (
      this.one("SELECT * FROM users WHERE kind = 'ms' AND name = ? COLLATE NOCASE ORDER BY last_seen DESC LIMIT 1", h.trim()) ||
      this.one("SELECT * FROM users WHERE kind = 'email' AND name = ? COLLATE NOCASE", h.trim())
    );
  }

  // Names that start with what was typed, for the search bar. People who turned off
  // "Let people find me" and anyone blocked either way are left out.
  search(me, url) {
    this.limit("search:" + me.id, 60, 60_000);
    const q = (url.searchParams.get("q") || "").trim().replace(/#.*$/, "");
    if (!/^[A-Za-z0-9_]{2,16}$/.test(q)) return json({ results: [] });
    const now = Date.now();
    const rows = this.all(
      `SELECT * FROM users u WHERE u.id != ?1 AND u.findable = 1 AND u.name LIKE ?2 ESCAPE '\\'
         AND NOT EXISTS (SELECT 1 FROM blocks b WHERE (b.blocker = ?1 AND b.blocked = u.id) OR (b.blocker = u.id AND b.blocked = ?1))
       ORDER BY (lower(u.name) = lower(?3)) DESC, (u.kind = 'ms') DESC, length(u.name), u.last_seen DESC LIMIT 12`,
      me.id, q.replace(/_/g, "\\_") + "%", q);
    const results = rows.map((u) => {
      const p = this.publicUser(u, now);
      p.status = "";
      p.relation = this.areFriends(me.id, u.id) ? "friend"
        : this.one("SELECT 1 AS ok FROM requests WHERE from_id = ? AND to_id = ?", me.id, u.id) ? "sent"
        : this.one("SELECT 1 AS ok FROM requests WHERE from_id = ? AND to_id = ?", u.id, me.id) ? "incoming" : "none";
      if (p.relation !== "friend") p.online = false;
      return p;
    });
    return json({ results });
  }

  findable(me, body) {
    this.sql.exec("UPDATE users SET findable = ? WHERE id = ?", body.findable === false ? 0 : 1, me.id);
    return json({ ok: true });
  }

  friendCount(id) {
    return this.one("SELECT COUNT(*) AS n FROM friends WHERE a = ?1 OR b = ?1", id).n;
  }

  makeFriends(x, y) {
    const [a, b] = this.pair(x, y);
    this.sql.exec("INSERT OR IGNORE INTO friends (a, b, since) VALUES (?, ?, ?)", a, b, Date.now());
    this.sql.exec("DELETE FROM requests WHERE (from_id = ? AND to_id = ?) OR (from_id = ? AND to_id = ?)", x, y, y, x);
  }

  request(me, body) {
    this.limit("request:" + me.id, 20, 3600_000);
    const byId = str(body.id, 80);
    const u = byId ? this.one("SELECT * FROM users WHERE id = ?", byId) : this.findByHandle(body.handle);
    if (!u) throw new ApiError("no_such_player", 404);
    if (u.id === me.id) throw new ApiError("thats_you");
    if (this.areFriends(me.id, u.id)) return json({ ok: true, result: "already_friends" });
    if (this.one("SELECT 1 AS ok FROM blocks WHERE blocker = ? AND blocked = ?", me.id, u.id))
      throw new ApiError("you_blocked_them");
    // If they blocked you, the request looks sent but they never see it.
    if (this.one("SELECT 1 AS ok FROM blocks WHERE blocker = ? AND blocked = ?", u.id, me.id))
      return json({ ok: true, result: "sent" });
    if (this.friendCount(me.id) >= MAX_FRIENDS) throw new ApiError("too_many_friends");
    if (this.one("SELECT 1 AS ok FROM requests WHERE from_id = ? AND to_id = ?", u.id, me.id)) {
      if (this.friendCount(u.id) >= MAX_FRIENDS) throw new ApiError("too_many_friends");
      this.makeFriends(me.id, u.id);
      return json({ ok: true, result: "friends" });
    }
    const pending = this.one("SELECT COUNT(*) AS n FROM requests WHERE from_id = ?", me.id).n;
    if (pending >= 50) throw new ApiError("too_many_requests");
    this.sql.exec("INSERT OR IGNORE INTO requests (from_id, to_id, created) VALUES (?, ?, ?)", me.id, u.id, Date.now());
    return json({ ok: true, result: "sent" });
  }

  accept(me, body) {
    const u = this.target(body, me);
    if (!this.one("SELECT 1 AS ok FROM requests WHERE from_id = ? AND to_id = ?", u.id, me.id)) throw new ApiError("no_request", 404);
    if (this.friendCount(me.id) >= MAX_FRIENDS || this.friendCount(u.id) >= MAX_FRIENDS) throw new ApiError("too_many_friends");
    this.makeFriends(me.id, u.id);
    return json({ ok: true });
  }

  decline(me, body) {
    const u = this.target(body, me);
    this.sql.exec("DELETE FROM requests WHERE from_id = ? AND to_id = ?", u.id, me.id);
    return json({ ok: true });
  }

  cancel(me, body) {
    const u = this.target(body, me);
    this.sql.exec("DELETE FROM requests WHERE from_id = ? AND to_id = ?", me.id, u.id);
    return json({ ok: true });
  }

  remove(me, body) {
    const u = this.target(body, me);
    const [a, b] = this.pair(me.id, u.id);
    this.sql.exec("DELETE FROM friends WHERE a = ? AND b = ?", a, b);
    return json({ ok: true });
  }

  block(me, body) {
    const u = this.target(body, me);
    const [a, b] = this.pair(me.id, u.id);
    this.sql.exec("DELETE FROM friends WHERE a = ? AND b = ?", a, b);
    this.sql.exec("DELETE FROM requests WHERE (from_id = ? AND to_id = ?) OR (from_id = ? AND to_id = ?)", me.id, u.id, u.id, me.id);
    this.sql.exec("INSERT OR IGNORE INTO blocks (blocker, blocked) VALUES (?, ?)", me.id, u.id);
    return json({ ok: true });
  }

  unblock(me, body) {
    const u = this.target(body, me);
    this.sql.exec("DELETE FROM blocks WHERE blocker = ? AND blocked = ?", me.id, u.id);
    return json({ ok: true });
  }

  // ---- chat ----------------------------------------------------------------

  // "I'm hosting": the same world invite to every friend at once.
  messageAll(me, body) {
    this.limit("all:" + me.id, 6, 3600_000);
    const invite = str(body.invite, 260);
    if (!invite || !ADDRESS_RE.test(invite.trim())) throw new ApiError("bad_address");
    const text = body.text === undefined ? "" : str(body.text, MAX_TEXT);
    if (text === null) throw new ApiError("too_long");
    const friends = this.all(
      "SELECT CASE WHEN a = ?1 THEN b ELSE a END AS id FROM friends WHERE a = ?1 OR b = ?1", me.id);
    const now = Date.now();
    let sent = 0;
    for (const f of friends) {
      if (this.blockedEitherWay(me.id, f.id)) continue;
      this.sql.exec("INSERT INTO messages (from_id, to_id, text, invite, created) VALUES (?, ?, ?, ?, ?)",
        me.id, f.id, text.trim(), invite.trim(), now);
      sent++;
    }
    return json({ ok: true, sent });
  }

  message(me, body) {
    this.limit("msg:" + me.id, 30, 60_000);
    const u = this.target({ id: body.to }, me);
    if (!this.areFriends(me.id, u.id) || this.blockedEitherWay(me.id, u.id)) throw new ApiError("not_friends", 403);
    const text = body.text === undefined ? "" : str(body.text, MAX_TEXT);
    if (text === null) throw new ApiError("too_long");
    let invite = null;
    if (body.invite !== undefined && body.invite !== null) {
      invite = str(body.invite, 260);
      if (!invite || !ADDRESS_RE.test(invite.trim())) throw new ApiError("bad_address");
      invite = invite.trim();
    }
    const clean = text.replace(/[\u0000-\u0008\u000b-\u001f\u007f]/g, "").trim();
    if (!clean && !invite) throw new ApiError("empty");
    this.sql.exec("INSERT INTO messages (from_id, to_id, text, invite, created) VALUES (?, ?, ?, ?, ?)",
      me.id, u.id, clean, invite, Date.now());
    const row = this.one("SELECT last_insert_rowid() AS id");
    return json({ ok: true, id: row.id });
  }
}
