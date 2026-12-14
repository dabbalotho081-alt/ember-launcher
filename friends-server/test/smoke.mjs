// Local test: start `npx wrangler dev --port 8787 --var MOJANG_SESSION_URL:http://127.0.0.1:8788/hasJoined --var MAIL_DEV:1`
// then run `node test/smoke.mjs`. A fake Mojang session server runs on port 8788.
import http from "node:http";
import assert from "node:assert/strict";

const BASE = process.env.EMBER_FRIENDS_URL || "http://127.0.0.1:8787";
const joined = new Map(); // serverId -> name
const mojang = http.createServer((req, res) => {
  const u = new URL(req.url, "http://x");
  if (u.pathname === "/hasJoined") {
    const name = u.searchParams.get("username");
    if (joined.get(u.searchParams.get("serverId")) === name) {
      res.writeHead(200, { "content-type": "application/json" });
      res.end(JSON.stringify({ id: "0123456789abcdef0123456789abcdef", name }));
    } else {
      res.writeHead(204);
      res.end();
    }
  }
});
await new Promise((r) => mojang.listen(8788, "127.0.0.1", r));

async function call(path, body, token, method) {
  const res = await fetch(BASE + path, {
    method: method || (body === undefined ? "GET" : "POST"),
    headers: { "content-type": "application/json", ...(token ? { authorization: "Bearer " + token } : {}) },
    body: body === undefined ? undefined : JSON.stringify(body),
  });
  return { status: res.status, body: await res.json() };
}
let r;

// Microsoft account: a demo account (never joined) is refused, a real one signs in.
r = await call("/v1/ms/challenge", {});
r = await call("/v1/ms/login", { name: "CarterMC", serverId: r.body.serverId });
assert.equal(r.status, 401, "unjoined login must fail");
r = await call("/v1/ms/challenge", {});
const sid = r.body.serverId;
joined.set(sid, "CarterMC");
r = await call("/v1/ms/login", { name: "CarterMC", serverId: sid });
assert.equal(r.status, 200, JSON.stringify(r.body));
const carter = r.body;
assert.equal(carter.handle, "CarterMC");
r = await call("/v1/ms/login", { name: "CarterMC", serverId: sid });
assert.equal(r.status, 401, "challenge must be single use");

// Offline accounts.
r = await call("/v1/offline/register", { name: "ember_player" });
assert.equal(r.status, 200);
const alex = r.body;
assert.match(alex.handle, /^ember_player#\d{4}$/);
r = await call("/v1/offline/register", { name: "bad name!" });
assert.equal(r.status, 400);
r = await call("/v1/offline/login", { id: alex.id, secret: alex.secret });
assert.equal(r.status, 200);
alex.token = r.body.token;
r = await call("/v1/offline/login", { id: alex.id, secret: "0".repeat(64) });
assert.equal(r.status, 401);
r = await call("/v1/offline/register", { name: "Sam_2" });
const sam = r.body;

// No token, no state.
r = await call("/v1/state");
assert.equal(r.status, 401);

// Friend request and accept.
r = await call("/v1/friends/request", { handle: alex.handle }, carter.token);
assert.equal(r.body.result, "sent");
r = await call("/v1/friends/request", { handle: "Nobody" }, carter.token);
assert.equal(r.status, 404);
r = await call("/v1/state", undefined, alex.token);
assert.equal(r.body.incoming.length, 1);
assert.equal(r.body.incoming[0].handle, "CarterMC");
assert.equal(r.body.incoming[0].verified, true);
r = await call("/v1/friends/accept", { id: carter.id }, alex.token);
assert.equal(r.status, 200);
r = await call("/v1/state", undefined, carter.token);
assert.equal(r.body.friends.length, 1);
assert.equal(r.body.friends[0].online, true);

// Chat and a world invite.
r = await call("/v1/messages", { to: alex.id, text: "hi" }, carter.token);
assert.equal(r.status, 200);
r = await call("/v1/messages", { to: alex.id, text: "join me", invite: "abc-def.e4mc.link" }, carter.token);
assert.equal(r.status, 200);
r = await call("/v1/messages", { to: alex.id, invite: "evil site/<x>" }, carter.token);
assert.equal(r.status, 400);
r = await call("/v1/messages", { to: sam.id, text: "not a friend" }, carter.token);
assert.equal(r.status, 403);
r = await call("/v1/state?since=0", undefined, alex.token);
assert.equal(r.body.messages.length, 2);
assert.equal(r.body.messages[1].invite, "abc-def.e4mc.link");
const lastId = r.body.lastId;
r = await call("/v1/state?since=" + lastId, undefined, alex.token);
assert.equal(r.body.messages.length, 0);

// Presence.
r = await call("/v1/presence", { status: "Playing 26.2 Max" }, alex.token);
r = await call("/v1/state", undefined, carter.token);
assert.equal(r.body.friends[0].status, "Playing 26.2 Max");

// Block: friendship ends, their requests vanish silently, no chat.
r = await call("/v1/friends/block", { id: carter.id }, alex.token);
r = await call("/v1/state", undefined, carter.token);
assert.equal(r.body.friends.length, 0);
r = await call("/v1/friends/request", { handle: alex.handle }, carter.token);
assert.equal(r.body.result, "sent");
r = await call("/v1/state", undefined, alex.token);
assert.equal(r.body.incoming.length, 0, "blocked person's request must not show");
assert.equal(r.body.blocked.length, 1);
assert.equal(r.body.messages.length, 0, "blocked person's messages hidden");
r = await call("/v1/friends/request", { handle: "CarterMC" }, alex.token);
assert.equal(r.status, 400, "can't request someone you blocked");
r = await call("/v1/friends/unblock", { id: carter.id }, alex.token);
r = await call("/v1/friends/request", { handle: "CarterMC" }, alex.token);
assert.equal(r.body.result, "sent");
r = await call("/v1/friends/request", { handle: alex.handle }, carter.token);
assert.equal(r.body.result, "friends", "crossing requests make friends");
r = await call("/v1/friends/remove", { id: alex.id }, carter.token);
r = await call("/v1/state", undefined, alex.token);
assert.equal(r.body.friends.length, 0);

// Decline and cancel.
await call("/v1/friends/request", { handle: sam.handle }, carter.token);
r = await call("/v1/friends/decline", { id: carter.id }, sam.token);
r = await call("/v1/state", undefined, carter.token);
assert.equal(r.body.outgoing.length, 0);
await call("/v1/friends/request", { handle: sam.handle }, carter.token);
await call("/v1/friends/cancel", { id: sam.id }, carter.token);
r = await call("/v1/state", undefined, sam.token);
assert.equal(r.body.incoming.length, 0);

// Sign out and delete account.
r = await call("/v1/logout", {}, sam.token);
r = await call("/v1/state", undefined, sam.token);
assert.equal(r.status, 401);
r = await call("/v1/account/delete", {}, alex.token);
r = await call("/v1/offline/login", { id: alex.id, secret: alex.secret });
assert.equal(r.status, 401);

// Message rate limit.
await call("/v1/friends/request", { handle: sam.handle }, carter.token);
r = await call("/v1/offline/login", { id: sam.id, secret: sam.secret });
sam.token = r.body.token;
await call("/v1/friends/accept", { id: carter.id }, sam.token);
let limited = false;
for (let i = 0; i < 35; i++) {
  r = await call("/v1/messages", { to: sam.id, text: "spam " + i }, carter.token);
  if (r.status === 429) limited = true;
}
assert.ok(limited, "message rate limit");

// Hosting: one invite to every friend.
r = await call("/v1/messages/all", { invite: "my-world.e4mc.link", text: "I'm hosting" }, sam.token);
assert.equal(r.status, 200);
assert.equal(r.body.sent, 1);
r = await call("/v1/state?since=0", undefined, carter.token);
assert.ok(r.body.messages.some((m) => m.invite === "my-world.e4mc.link"));
r = await call("/v1/messages/all", { invite: "bad address!" }, sam.token);
assert.equal(r.status, 400);

// Email sign-in: a code, then a name of your own.
const mail = "Jamie.Test@example.com";
r = await call("/v1/email/start", { email: "not an email" });
assert.equal(r.status, 400);
r = await call("/v1/email/start", { email: mail });
assert.equal(r.status, 200, JSON.stringify(r.body));
const code1 = r.body.devCode;
assert.match(code1, /^\d{6}$/);
r = await call("/v1/email/verify", { email: mail, code: code1 === "123456" ? "654321" : "123456" });
assert.equal(r.status, 401);
assert.equal(r.body.error, "wrong_code");
r = await call("/v1/email/verify", { email: mail.toLowerCase(), code: code1 });
assert.equal(r.status, 200, JSON.stringify(r.body));
assert.equal(r.body.needName, true);
const ticket = r.body.ticket;
r = await call("/v1/email/verify", { email: mail, code: code1 });
assert.equal(r.status, 401, "code must be single use");
r = await call("/v1/email/name", { ticket, name: "CarterMC" });
assert.equal(r.status, 409, "a Microsoft name can't be taken");
r = await call("/v1/email/name", { ticket, name: "bad name" });
assert.equal(r.status, 400);
r = await call("/v1/email/name", { ticket, name: "Jamie_J" });
assert.equal(r.status, 200, JSON.stringify(r.body));
const jamie = r.body;
assert.equal(jamie.handle, "Jamie_J");
r = await call("/v1/email/name", { ticket, name: "Jamie_K" });
assert.equal(r.status, 401, "ticket must be single use");
// Signing in again with the same address finds the same account.
r = await call("/v1/email/start", { email: " jamie.test@EXAMPLE.com " });
r = await call("/v1/email/verify", { email: mail, code: r.body.devCode });
assert.equal(r.status, 200);
assert.equal(r.body.id, jamie.id);
assert.equal(r.body.handle, "Jamie_J");
// Too many wrong codes ends the code.
r = await call("/v1/email/start", { email: mail });
const code3 = r.body.devCode;
for (let i = 0; i < 5; i++) await call("/v1/email/verify", { email: mail, code: "000000" === code3 ? "111111" : "000000" });
r = await call("/v1/email/verify", { email: mail, code: code3 });
assert.equal(r.status, 401);
assert.equal(r.body.error, "code_expired");
// A second address can't take the same name.
r = await call("/v1/email/start", { email: "other@example.com" });
r = await call("/v1/email/verify", { email: "other@example.com", code: r.body.devCode });
r = await call("/v1/email/name", { ticket: r.body.ticket, name: "jamie_j" });
assert.equal(r.status, 409);

// Search: names that start with what was typed.
r = await call("/v1/users/search?q=Jam", undefined, carter.token);
assert.equal(r.status, 200);
assert.ok(r.body.results.some((p) => p.id === jamie.id && p.relation === "none"), JSON.stringify(r.body));
r = await call("/v1/users/search?q=j", undefined, carter.token);
assert.equal(r.body.results.length, 0, "one letter is too short");
r = await call("/v1/users/search?q=Sam", undefined, carter.token);
assert.ok(r.body.results.some((p) => p.id === sam.id && p.relation === "friend"));
r = await call("/v1/friends/request", { id: jamie.id }, carter.token);
assert.equal(r.body.result, "sent");
r = await call("/v1/users/search?q=Jamie_J", undefined, carter.token);
assert.equal(r.body.results[0].relation, "sent");
r = await call("/v1/users/search?q=Carter", undefined, jamie.token);
assert.equal(r.body.results[0].relation, "incoming");
r = await call("/v1/state?since=0", undefined, jamie.token);
assert.equal(r.body.me.kind, "email");
assert.equal(r.body.me.findable, true);
// Turning off "Let people find me" hides you from search.
await call("/v1/account/findable", { findable: false }, jamie.token);
r = await call("/v1/users/search?q=Jamie", undefined, carter.token);
assert.ok(!r.body.results.some((p) => p.id === jamie.id));
await call("/v1/account/findable", { findable: true }, jamie.token);
// Blocking hides you from each other's search.
await call("/v1/friends/block", { id: carter.id }, jamie.token);
r = await call("/v1/users/search?q=Jamie", undefined, carter.token);
assert.ok(!r.body.results.some((p) => p.id === jamie.id));
r = await call("/v1/users/search?q=Carter", undefined, jamie.token);
assert.equal(r.body.results.length, 0);
await call("/v1/friends/unblock", { id: carter.id }, jamie.token);
// Deleting an email account frees the address.
await call("/v1/account/delete", {}, jamie.token);
r = await call("/v1/email/start", { email: "fresh@example.com" });
r = await call("/v1/email/verify", { email: "fresh@example.com", code: r.body.devCode });
assert.equal(r.body.needName, true);

console.log("all friends service checks passed");
mojang.close();
