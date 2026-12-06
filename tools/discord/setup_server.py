#!/usr/bin/env python3
"""Sets up the project's Discord server from tools/discord/server.json through the Discord bot API (v10).

Creates what is missing (roles, categories, channels, the pinned info messages, the release webhook),
brings what exists to the layout (names with emoji, role colours, the bot's pinned messages, the icon)
and leaves everything else alone, so it can be run again after server.json changes. The bot must be on the server
with the Administrator permission. Standard library only.

  tools/discord/setup_server.py [--guild ID] [--dry-run] [--icon]

The bot token is read from ~/.config/xray-native/discord-bot.token (never printed); the release webhook's
URL, a secret, goes to ~/.config/xray-native/discord-releases.webhook (mode 600).
"""
import argparse
import base64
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
VIEW_CHANNEL = 1 << 10
# permission names server.json may use (Discord developer docs, "Permissions")
PERMISSIONS = {
    "CREATE_INSTANT_INVITE": 1 << 0, "KICK_MEMBERS": 1 << 1, "BAN_MEMBERS": 1 << 2, "MANAGE_CHANNELS": 1 << 4,
    "MANAGE_GUILD": 1 << 5, "ADD_REACTIONS": 1 << 6, "VIEW_AUDIT_LOG": 1 << 7, "PRIORITY_SPEAKER": 1 << 8,
    "STREAM": 1 << 9, "VIEW_CHANNEL": 1 << 10, "SEND_MESSAGES": 1 << 11, "MANAGE_MESSAGES": 1 << 13,
    "EMBED_LINKS": 1 << 14, "ATTACH_FILES": 1 << 15, "READ_MESSAGE_HISTORY": 1 << 16, "MENTION_EVERYONE": 1 << 17,
    "USE_EXTERNAL_EMOJIS": 1 << 18, "CONNECT": 1 << 20, "SPEAK": 1 << 21, "MUTE_MEMBERS": 1 << 22,
    "MOVE_MEMBERS": 1 << 24, "USE_VAD": 1 << 25, "CHANGE_NICKNAME": 1 << 26, "MANAGE_NICKNAMES": 1 << 27,
    "MANAGE_ROLES": 1 << 28, "MANAGE_WEBHOOKS": 1 << 29, "USE_APPLICATION_COMMANDS": 1 << 31,
    "MANAGE_THREADS": 1 << 34, "CREATE_PUBLIC_THREADS": 1 << 35, "SEND_MESSAGES_IN_THREADS": 1 << 38,
    "MODERATE_MEMBERS": 1 << 40,
}


def permission_bits(names):
    bits = 0
    for n in names:
        if n not in PERMISSIONS:
            sys.exit(f"server.json: unknown permission {n}")
        bits |= PERMISSIONS[n]
    return str(bits)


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


def overwrites(everyone, role_ids, readonly, private):
    # readonly: everyone reads, roles in `readonly` (a list) post; private: only the listed roles see it
    talk = str(SEND_MESSAGES | CREATE_THREADS | ADD_REACTIONS)
    o = []
    if private:
        o.append({"id": everyone, "type": 0, "allow": "0", "deny": str(VIEW_CHANNEL)})
        o += [{"id": role_ids[r], "type": 0, "allow": str(VIEW_CHANNEL), "deny": "0"} for r in private]
    if readonly:
        o.append({"id": everyone, "type": 0, "allow": "0", "deny": talk})
        if isinstance(readonly, list):
            o += [{"id": role_ids[r], "type": 0, "allow": talk, "deny": "0"} for r in readonly]
    merged = {}
    for x in o:  # one overwrite per role
        m = merged.setdefault(x["id"], {"id": x["id"], "type": 0, "allow": 0, "deny": 0})
        m["allow"] |= int(x["allow"])
        m["deny"] |= int(x["deny"])
    return [dict(m, allow=str(m["allow"]), deny=str(m["deny"])) for m in merged.values()]


def same_overwrites(a, b):
    key = lambda o: (o["id"], int(o["allow"]), int(o["deny"]))
    return sorted(map(key, a or [])) == sorted(map(key, b or []))


def channel_payload(spec, kind, parent, everyone, readonly, private=None, role_ids=None):
    p = {"name": spec["name"], "type": kind}
    if spec.get("topic"):
        p["topic"] = spec["topic"]
    if parent:
        p["parent_id"] = parent
    if readonly or private:
        p["permission_overwrites"] = overwrites(everyone, role_ids or {}, readonly, private)
    if kind == FORUM and spec.get("tags"):
        p["available_tags"] = [{"name": t} for t in spec["tags"]]
    return p


def mention_channels(value, ids):
    # server.json writes <#name>; Discord needs <#id> (in every string of an embed)
    if isinstance(value, str):
        for name, cid in ids.items():
            value = value.replace(f"<#{name}>", f"<#{cid}>")
        return value
    if isinstance(value, list):
        return [mention_channels(v, ids) for v in value]
    if isinstance(value, dict):
        return {k: mention_channels(v, ids) for k, v in value.items()}
    return value


def full_name(spec, sep):
    return f"{spec['emoji']}{sep}{spec['name']}" if spec.get("emoji") else spec["name"]


def base_name(name, sep):
    # "📦・releases" -> "releases", "📌 INFO" -> "info": matches channels made before the emoji were added
    return name.split(sep, 1)[-1].lower()


def embed_of(msg, accent):
    e = {"color": accent, "title": msg["title"], "description": msg["description"]}
    if msg.get("url"):
        e["url"] = msg["url"]
    if msg.get("thumbnail"):
        e["thumbnail"] = {"url": msg["thumbnail"]}
    if msg.get("fields"):
        e["fields"] = [{"name": f["name"], "value": f["value"], "inline": False} for f in msg["fields"]]
    return e


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--guild", help="server id (needed when the bot is on more than one server)")
    ap.add_argument("--dry-run", action="store_true", help="only print what would be created")
    ap.add_argument("--icon", action="store_true", help="set the icon even when the server has one")
    args = ap.parse_args()

    try:
        token = open(TOKEN_FILE).read().strip()
    except OSError as e:
        sys.exit(f"no bot token: {e}")
    layout = json.load(open(LAYOUT, encoding="utf-8"))
    accent = layout.get("accent", 0)
    api = Api(token, args.dry_run)
    me = api.call("GET", "/users/@me")
    guild = pick_guild(api, args.guild)
    gid = guild["id"]
    print(f"server: {guild['name']} ({gid})")
    if layout.get("name") and guild["name"] != layout["name"]:
        print(f"rename the server to {layout['name']}")
        api.call("PATCH", f"/guilds/{gid}", {"name": layout["name"]})
    if layout.get("icon") and (args.icon or not guild.get("icon")):
        path = os.path.normpath(os.path.join(os.path.dirname(LAYOUT), layout["icon"]))
        print(f"server icon from {path}")
        with open(path, "rb") as f:
            api.call("PATCH", f"/guilds/{gid}", {"icon": "data:image/png;base64," + base64.b64encode(f.read()).decode()})

    roles = {r["name"]: r for r in api.call("GET", f"/guilds/{gid}/roles")}
    everyone = gid  # the @everyone role has the server's id
    if "everyone" in layout:
        bits = permission_bits(layout["everyone"])
        if roles["@everyone"]["permissions"] != bits:
            print("role @everyone: permissions")
            api.call("PATCH", f"/guilds/{gid}/roles/{everyone}", {"permissions": bits})
    role_ids = {}
    for spec in layout["roles"]:
        body = {"name": spec["name"], "color": spec.get("color", 0), "hoist": spec.get("hoist", False),
                "mentionable": spec.get("mentionable", False), "permissions": permission_bits(spec.get("permissions", []))}
        r = roles.get(spec["name"])
        if not r:
            print(f"role {spec['name']}")
            r = api.call("POST", f"/guilds/{gid}/roles", body)
        elif any(r[k] != body[k] for k in ("color", "hoist", "mentionable", "permissions")):
            print(f"role {spec['name']}: updated")
            api.call("PATCH", f"/guilds/{gid}/roles/{r['id']}", body)
        role_ids[spec["name"]] = r["id"]
    # the layout lists roles top to bottom, right under the bot's own role
    order = [{"id": role_ids[spec["name"]], "position": len(layout["roles"]) - i} for i, spec in enumerate(layout["roles"])]
    current = {r["id"]: r["position"] for r in api.call("GET", f"/guilds/{gid}/roles")}
    if not args.dry_run and any(current.get(o["id"]) != o["position"] for o in order):
        print("role order")
        try:
            api.call("PATCH", f"/guilds/{gid}/roles", order)
        except ApiError as e:
            print(f"  not changed ({e}): drag the bot's role to the top in Server Settings > Roles and run again")

    existing = api.call("GET", f"/guilds/{gid}/channels")
    ids = {}
    made = []  # (channel spec, channel id) in layout order
    for cat in layout["categories"]:
        cname = full_name(cat, " ")
        c = next((x for x in existing
                  if x["type"] == CATEGORY and base_name(x["name"], " ") == cat["name"].lower()), None)
        if not c:
            print(f"category {cname}")
            c = api.call("POST", f"/guilds/{gid}/channels",
                         channel_payload({"name": cname}, CATEGORY, None, everyone, cat.get("readonly"),
                                         cat.get("private"), role_ids))
        else:
            want = overwrites(everyone, role_ids, cat.get("readonly"), cat.get("private"))
            patch = {}
            if c["name"] != cname:
                patch["name"] = cname
            if (cat.get("readonly") or cat.get("private")) and not same_overwrites(want, c.get("permission_overwrites")):
                patch["permission_overwrites"] = want
            if patch:
                print(f"category {cname}: " + ", ".join(patch))
                api.call("PATCH", f"/channels/{c['id']}", patch)
        for spec in cat["channels"]:
            kind = FORUM if spec.get("type") == "forum" else TEXT
            name = full_name(spec, "・")
            ch = next((x for x in existing if x.get("parent_id") == c["id"] and x["type"] != CATEGORY
                       and base_name(x["name"], "・") == spec["name"]), None)
            readonly = spec.get("readonly", cat.get("readonly"))
            private = spec.get("private", cat.get("private"))
            if ch:
                patch = {}
                if ch["name"] != name or (ch.get("topic") or "") != spec.get("topic", ""):
                    patch.update(name=name, topic=spec.get("topic", ""))
                if readonly or private:
                    want = overwrites(everyone, role_ids, readonly, private)
                    if not same_overwrites(want, ch.get("permission_overwrites")):
                        patch["permission_overwrites"] = want
                have_tags = {t["name"] for t in ch.get("available_tags") or []}
                if ch["type"] == FORUM and spec.get("tags") and not set(spec["tags"]) <= have_tags:
                    # keep tags posts already carry (by id), add the missing ones
                    patch["available_tags"] = (ch.get("available_tags") or []) + \
                        [{"name": t} for t in spec["tags"] if t not in have_tags]
                if patch:
                    print(f"channel #{name}: " + ", ".join(patch))
                    api.call("PATCH", f"/channels/{ch['id']}", patch)
            if not ch:
                print(f"channel #{name}" + (" (forum)" if kind == FORUM else ""))
                payload = channel_payload(dict(spec, name=name), kind, c["id"], everyone, readonly, private, role_ids)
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

    settings = layout.get("settings", {})
    patch = {}
    if settings.get("system_channel") in ids:
        patch["system_channel_id"] = ids[settings["system_channel"]]
    for key in ("default_message_notifications", "verification_level", "explicit_content_filter"):
        if key in settings:
            patch[key] = settings[key]
    if patch:
        print("server settings: " + ", ".join(patch))
        api.call("PATCH", f"/guilds/{gid}", patch)

    for spec, cid in made:
        key = spec.get("message")
        if key and not args.dry_run:
            body = {"content": "", "embeds": [mention_channels(embed_of(layout["messages"][key], accent), ids)]}
            pins = api.call("GET", f"/channels/{cid}/pins")
            mine = next((m for m in pins if m["author"]["id"] == me["id"]), None)
            if mine:
                print(f"message in #{spec['name']} updated")
                api.call("PATCH", f"/channels/{cid}/messages/{mine['id']}", body)
            else:
                print(f"message in #{spec['name']}")
                m = api.call("POST", f"/channels/{cid}/messages", body)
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
