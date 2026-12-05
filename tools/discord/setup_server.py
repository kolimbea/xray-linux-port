#!/usr/bin/env python3
"""Sets up the project's Discord server from tools/discord/server.json through the Discord bot API (v10).

Creates what is missing (roles, categories, channels, the pinned info messages, the release webhook) and
leaves what exists alone, so it can be run again after server.json changes. The bot must be on the server
with the Administrator permission. Standard library only.

  tools/discord/setup_server.py [--guild ID] [--dry-run]

The bot token is read from ~/.config/xray-native/discord-bot.token (never printed); the release webhook's
URL, a secret, goes to ~/.config/xray-native/discord-releases.webhook (mode 600).
"""
import argparse
import json
import os
import sys
import time
import urllib.error
import urllib.request

API = "https://discord.com/api/v10"
CONF = os.path.expanduser("~/.config/xray-native")
TOKEN_FILE = os.path.join(CONF, "discord-bot.token")
WEBHOOK_FILE = os.path.join(CONF, "discord-releases.webhook")
LAYOUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "server.json")

TEXT, CATEGORY, FORUM = 0, 4, 15
SEND_MESSAGES = 1 << 11
CREATE_THREADS = (1 << 35) | (1 << 36)  # public and private threads
ADD_REACTIONS = 1 << 6


class ApiError(Exception):
    pass


class Api:
    def __init__(self, token, dry_run):
        self.token = token
        self.dry_run = dry_run

    def call(self, method, path, body=None):
        if self.dry_run and method != "GET":
            print(f"  (dry run) {method} {path}")
            return {"id": "0"}
        data = json.dumps(body).encode() if body is not None else None
        for _ in range(5):
            req = urllib.request.Request(API + path, data=data, method=method, headers={
                "Authorization": "Bot " + self.token,
                "User-Agent": "DiscordBot (local, 1.0)",
                "Content-Type": "application/json",
            })
            try:
                with urllib.request.urlopen(req, timeout=30) as r:
                    raw = r.read()
                    return json.loads(raw) if raw else None
            except urllib.error.HTTPError as e:
                text = e.read().decode(errors="replace")
                if e.code == 429:  # rate limited: wait as told
                    time.sleep(float(json.loads(text).get("retry_after", 1.0)) + 0.1)
                    continue
                raise ApiError(f"{method} {path}: HTTP {e.code}: {text[:300]}") from None
        raise ApiError(f"{method} {path}: still rate limited after 5 tries")


def pick_guild(api, wanted):
    guilds = api.call("GET", "/users/@me/guilds")
    if wanted:
        for g in guilds:
            if g["id"] == wanted:
                return g
        sys.exit(f"the bot is not on the server {wanted}")
    if len(guilds) != 1:
        names = ", ".join(f"{g['name']} ({g['id']})" for g in guilds) or "none"
        sys.exit(f"the bot is on {len(guilds)} servers ({names}): pass --guild ID")
    return guilds[0]


def channel_payload(spec, kind, parent, everyone, readonly):
    p = {"name": spec["name"], "type": kind}
    if spec.get("topic"):
        p["topic"] = spec["topic"]
    if parent:
        p["parent_id"] = parent
    if readonly:
        p["permission_overwrites"] = [{"id": everyone, "type": 0, "allow": "0",
                                       "deny": str(SEND_MESSAGES | CREATE_THREADS | ADD_REACTIONS)}]
    return p


def mention_channels(text, ids):
    # server.json writes <#name>; Discord needs <#id>
    for name, cid in ids.items():
        text = text.replace(f"<#{name}>", f"<#{cid}>")
    return text


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--guild", help="server id (needed when the bot is on more than one server)")
    ap.add_argument("--dry-run", action="store_true", help="only print what would be created")
    args = ap.parse_args()

    try:
        token = open(TOKEN_FILE).read().strip()
    except OSError as e:
        sys.exit(f"no bot token: {e}")
    layout = json.load(open(LAYOUT, encoding="utf-8"))
    api = Api(token, args.dry_run)
    me = api.call("GET", "/users/@me")
    guild = pick_guild(api, args.guild)
    gid = guild["id"]
    print(f"server: {guild['name']} ({gid})")
    if layout.get("name") and guild["name"] != layout["name"]:
        print(f"rename the server to {layout['name']}")
        api.call("PATCH", f"/guilds/{gid}", {"name": layout["name"]})

    roles = {r["name"]: r for r in api.call("GET", f"/guilds/{gid}/roles")}
    everyone = gid  # the @everyone role has the server's id
    for spec in layout["roles"]:
        if spec["name"] in roles:
            continue
        print(f"role {spec['name']}")
        api.call("POST", f"/guilds/{gid}/roles", {"name": spec["name"], "color": spec.get("color", 0),
                                                 "hoist": spec.get("hoist", False), "mentionable": False})

    existing = api.call("GET", f"/guilds/{gid}/channels")
    by_key = {(c["name"], c.get("parent_id"), c["type"] == CATEGORY): c for c in existing}
    ids = {}
    made = []  # (channel spec, channel id) in layout order
    for cat in layout["categories"]:
        c = next((x for x in existing if x["type"] == CATEGORY and x["name"].lower() == cat["name"].lower()), None)
        if not c:
            print(f"category {cat['name']}")
            c = api.call("POST", f"/guilds/{gid}/channels",
                         channel_payload({"name": cat["name"]}, CATEGORY, None, everyone, cat.get("readonly")))
        for spec in cat["channels"]:
            kind = FORUM if spec.get("type") == "forum" else TEXT
            ch = by_key.get((spec["name"], c["id"], False))
            if not ch:
                print(f"channel #{spec['name']}" + (" (forum)" if kind == FORUM else ""))
                payload = channel_payload(spec, kind, c["id"], everyone, cat.get("readonly"))
                try:
                    ch = api.call("POST", f"/guilds/{gid}/channels", payload)
                except ApiError as e:
                    if kind != FORUM:
                        raise
                    # forum channels can need the server's Community setting: a text channel stands in
                    print(f"  forum refused ({e}); made a text channel instead")
                    payload["type"] = TEXT
                    ch = api.call("POST", f"/guilds/{gid}/channels", payload)
            ids[spec["name"]] = ch["id"]
            made.append((spec, ch["id"]))

    for spec, cid in made:
        key = spec.get("message")
        if key and not args.dry_run:
            pins = api.call("GET", f"/channels/{cid}/pins")
            if any(m["author"]["id"] == me["id"] for m in pins):
                continue
            print(f"message in #{spec['name']}")
            m = api.call("POST", f"/channels/{cid}/messages",
                         {"content": mention_channels(layout["messages"][key], ids)})
            api.call("PUT", f"/channels/{cid}/pins/{m['id']}")
        hook = spec.get("webhook")
        if hook and not args.dry_run:
            hooks = api.call("GET", f"/channels/{cid}/webhooks")
            w = next((h for h in hooks if h["name"] == hook and h.get("token")), None)
            if not w:
                print(f"webhook '{hook}' in #{spec['name']}")
                w = api.call("POST", f"/channels/{cid}/webhooks", {"name": hook})
            fd = os.open(WEBHOOK_FILE, os.O_WRONLY | os.O_CREAT | os.O_TRUNC, 0o600)
            with os.fdopen(fd, "w") as f:
                f.write(f"https://discord.com/api/webhooks/{w['id']}/{w['token']}")
            print(f"  webhook URL saved to {WEBHOOK_FILE}")

    print("done")


if __name__ == "__main__":
    main()
