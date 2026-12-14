// Local test: start `npx wrangler dev --port 8787 --var MOJANG_SESSION_URL:http://127.0.0.1:8788/hasJoined`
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

console.log("all friends service checks passed");
mojang.close();
