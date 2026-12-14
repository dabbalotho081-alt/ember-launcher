# Ember friends and chat service

[![Deploy to Cloudflare](https://deploy.workers.cloudflare.com/button)](https://deploy.workers.cloudflare.com/?url=https://github.com/dabbalotho081-alt/ember-launcher/tree/main/friends-server)

Press the button, sign in to Cloudflare (a free account is enough) and connect GitHub when it asks,
then press **Create and Deploy**. When it finishes, copy the `workers.dev` address. Ember uses it
when it's built in as `kDefaultServer`, or people paste it under Friends > Change service address.

Runs on Cloudflare Workers with one Durable Object that keeps its data in SQLite, inside the free plan.

## Email sign-in

People can sign in with an email address: the service emails a 6-digit code, and the first time they
pick a name. Addresses are never stored, only a salted hash. Codes are sent with Brevo's free email API:

1. Make a free account at brevo.com.
2. Add and verify a sender address (Senders, Domains & Dedicated IPs > Senders).
3. Make an API key (SMTP & API > API Keys).
4. In Cloudflare, open Workers & Pages > ember-friends > Settings > Variables and Secrets, and add two
   **Secrets**: `BREVO_API_KEY` (the key) and `MAIL_FROM` (the sender address).

Without them, email sign-in says it isn't set up, and Minecraft-account sign-in still works.
A sender on a free address like Gmail works, but some codes may land in spam; a sender on your own
domain fixes that.

## Testing locally

    npx wrangler dev --port 8787 --var MOJANG_SESSION_URL:http://127.0.0.1:8788/hasJoined --var MAIL_DEV:1
    node test/smoke.mjs
