#!/usr/bin/env python3
"""Mod compatibility audit: what mods expect from the engine that this port does not provide.

Reads every mod folder of an MO2 install (enabled or not; the install is only read) and the engine
sources, then reports per finding the mods that use it:
  - console commands run from scripts (get_console():execute / exec_console_cmd) that the engine does
    not register;
  - Windows-only calls from Lua: LuaJIT FFI libraries (ffi.load, ffi.C with kernel32/user32 names),
    io.popen / os.execute command lines;
  - native libraries shipped in a mod (.dll / .asi), which cannot load on Linux;
  - with --api DIR: Lua API the mods call that the engine does not export. DIR holds the engine's own
    listing, made in the game by tools/fixtures/zz_api_dump.script (copy it into a fixture's
    gamedata/scripts, create appdata/api_dump.txt, load a level): lua_api_globals.txt (C functions
    of _G and of engine namespaces) and the engine log with the lua_help output (classes and methods;
    needs an engine built with -DXR_LUA_HELP=ON). A call counts as missing when neither the engine nor
    any Lua script (--base-scripts, the vanilla scripts, and every scanned mod) defines the name.

Usage: mod_audit.py [--engine SRC] [--mods MODS_DIR ...] [--modlist modlist.txt] [--out DIR]
                    [--api DIR --base-scripts DIR]
  defaults: build/mt-wt/src, ~/Games/gamma/gamma/mods, the G.A.M.M.A profile's modlist.txt,
  build/modaudit. Writes report.md and findings.json to --out.
"""
import argparse
import collections
import json
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

CMD_REG = re.compile(r'CMD[0-9]\s*\(\s*[A-Za-z0-9_:<>, ]+?\s*,\s*"([^"]+)"', re.S)
# get_console():execute("cmd args"), exec_console_cmd("cmd"); a string literal start is enough
# group 3: the string ends right after the name and is joined with more text ("slot_" .. i): a name prefix
CON_CALL = re.compile(r'(?:get_console\(\)\s*:\s*execute|exec_console_cmd)\s*\(\s*(["\'])\s*([A-Za-z_][A-Za-z0-9_]*)(\1\s*\.\.)?')
FFI_LOAD = re.compile(r'ffi\s*\.\s*load\s*\(\s*["\']([^"\']+)["\']')
FFI_CDEF_WIN = re.compile(r'\b(GetAsyncKeyState|GetKeyState|MessageBox[AW]?|GetModuleHandle[AW]?|ShellExecute[AW]?|'
                          r'GetTickCount|QueryPerformanceCounter|Sleep|GetCursorPos|SetCursorPos|'
                          r'OpenClipboard|GetClipboardData|CreateFile[AW]?|GetSystemMetrics)\s*\(')
POPEN = re.compile(r'\b(io\.popen|os\.execute)\s*\(\s*([^)\n]{0,120})')
NATIVE_EXT = ('.dll', '.asi')

# ---- Lua API ----
# comments and string contents are blanked before matching, so text in them is not taken for calls
LUA_LONG = re.compile(r'--\[(=*)\[.*?\]\1\]|\[(=*)\[.*?\]\2\]', re.S)
LUA_LINE_COMMENT = re.compile(r'--[^\n]*')
LUA_STRING = re.compile(r'"(?:\\.|[^"\\\n])*"|\'(?:\\.|[^\'\\\n])*\'')
NS_CALL = re.compile(r'(?<![\w.:])([A-Za-z_]\w*)\s*\.\s*([A-Za-z_]\w*)\s*\(')
METHOD_CALL = re.compile(r':\s*([A-Za-z_]\w*)\s*[({"\']')
# names a script defines: functions, methods, fields and variables assigned, locals, parameters
DEF_FUNC = re.compile(r'\bfunction\s+(?:[\w.]+[.:])?([A-Za-z_]\w*)\s*\(([^)]*)\)')
DEF_ANON = re.compile(r'\bfunction\s*\(([^)]*)\)')
DEF_ASSIGN = re.compile(r'(?<![=<>~])\b([A-Za-z_]\w*)\s*=(?!=)')
DEF_LOCAL = re.compile(r'\blocal\s+([\w\s,]+)')
DEF_FOR = re.compile(r'\bfor\s+([\w\s,]+?)\s+(?:in|=)')
# methods of Lua strings and files (s:format(), f:read())
LUA_KEYWORDS = set('and break do else elseif end false for function goto if in local nil not or repeat '
                   'return then true until while'.split())
LUA_STD_METHODS = set('byte char dump find format gmatch gsub len lower match rep reverse sub upper '
                      'close flush lines read seek setvbuf write'.split())


def lua_code(text, keep_strings=False):
    """The script with comments removed and string contents blanked (or kept)."""
    text = LUA_LONG.sub(lambda m: '\n' * m.group(0).count('\n'), text)
    if keep_strings:
        # strings first, so a "--" inside one is not taken for a comment
        strings = []
        text = LUA_STRING.sub(lambda m: strings.append(m.group(0)) or f'\0{len(strings) - 1}\0', text)
        text = LUA_LINE_COMMENT.sub('', text)
        return re.sub(r'\0(\d+)\0', lambda m: strings[int(m.group(1))], text)
    text = LUA_STRING.sub('""', text)
    return LUA_LINE_COMMENT.sub('', text)


def lua_defined(code, names):
    for name, params in DEF_FUNC.findall(code):
        names.add(name)
        names.update(p.strip() for p in params.split(','))
    for params in DEF_ANON.findall(code):
        names.update(p.strip() for p in params.split(','))
    names.update(DEF_ASSIGN.findall(code))
    for group in DEF_LOCAL.findall(code) + DEF_FOR.findall(code):
        names.update(n.strip() for n in group.split(','))


def engine_lua_api(api_dir):
    """(namespaces {table: {functions}}, global functions and classes, class members) the engine exports."""
    namespaces = collections.defaultdict(set)
    globals_ = set()
    members = set()
    path = os.path.join(api_dir, 'lua_api_globals.txt')
    for line in open(path, encoding='utf-8', errors='replace'):
        kind, _, name = line.strip().partition(' ')
        if kind == 'N' and '.' in name:
            t, f = name.split('.', 1)
            namespaces[t].add(f)
        elif kind in ('G', 'U'):
            globals_.add(name)
    in_class = False
    for log in sorted(f for f in os.listdir(api_dir) if f.endswith('.log')):
        for line in open(os.path.join(api_dir, log), encoding='utf-8', errors='replace'):
            m = re.match(r'(?:C\+\+|LUA) class (\w+)', line)
            if m:
                in_class = True
                globals_.add(m.group(1))
                continue
            if in_class:
                if line.startswith('};'):
                    in_class = False
                    continue
                m = re.match(r'\s+(?:function|property|const)\s+(\w+)', line)
                if m:
                    members.add(m.group(1))
            m = re.match(r'\s+function (\w+)\(', line)   # namespace functions of lua_help
            if m and not in_class:
                globals_.add(m.group(1))
    if not members:
        sys.exit(f'no lua_help class listing in {api_dir}/*.log (engine built with -DXR_LUA_HELP=ON?)')
    return namespaces, globals_, members


def engine_commands(src):
    found = set()
    for d, _, files in os.walk(src):
        for f in files:
            if f.endswith(('.cpp', '.h')):
                try:
                    text = open(os.path.join(d, f), encoding='utf-8', errors='replace').read()
                except OSError as e:
                    print(f'! cannot read {f}: {e}', file=sys.stderr)
                    continue
                found.update(CMD_REG.findall(text))
    return found


def read_modlist(path):
    state = {}
    if not path or not os.path.exists(path):
        return state
    for line in open(path, encoding='utf-8', errors='replace'):
        line = line.rstrip('\r\n')
        if line[:1] in '+-' and not line.endswith('_separator'):
            state[line[1:]] = line[0] == '+'
    return state


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--engine', default=os.path.join(ROOT, 'build/mt-wt/src'))
    ap.add_argument('--mods', nargs='+', default=[os.path.expanduser('~/Games/gamma/gamma/mods')])
    ap.add_argument('--modlist', default=os.path.expanduser('~/Games/gamma/gamma/profiles/G.A.M.M.A/modlist.txt'))
    ap.add_argument('--out', default=os.path.join(ROOT, 'build/modaudit'))
    ap.add_argument('--api', help='folder with lua_api_globals.txt and the lua_help engine log')
    ap.add_argument('--base-scripts', help='vanilla Anomaly scripts (tools/extract_tree $game_scripts$)')
    a = ap.parse_args()
    if a.api and not a.base_scripts:
        sys.exit('--api needs --base-scripts')

    cmds = engine_commands(a.engine)
    if not cmds:
        sys.exit(f'no console commands found under {a.engine}')
    enabled = read_modlist(a.modlist)

    missing_cmd = collections.defaultdict(set)   # command -> mods
    ffi = collections.defaultdict(set)           # "ffi.load(x)" / "FFI GetAsyncKeyState" -> mods
    shell = collections.defaultdict(set)         # "io.popen(...)" -> mods
    native = collections.defaultdict(set)        # file -> mods
    mods = []   # (name, folder)
    for top in a.mods:
        mods += [(m, os.path.join(top, m)) for m in sorted(os.listdir(top)) if os.path.isdir(os.path.join(top, m))]
    defined = set()                              # names any Lua script defines
    modules = set()                              # script file names: their tables are not engine namespaces
    calls = []                                   # (mod, kind, name) of Lua API calls, checked at the end
    if a.api:
        for d, _, files in os.walk(a.base_scripts):
            for f in files:
                if f.lower().endswith('.script'):
                    modules.add(f.lower()[:-7])
                    lua_defined(lua_code(open(os.path.join(d, f), encoding='utf-8', errors='replace').read()), defined)
    for mod, base in mods:
        for d, _, files in os.walk(base):
            for f in files:
                low = f.lower()
                path = os.path.join(d, f)
                if low.endswith(NATIVE_EXT):
                    native[os.path.relpath(path, base)].add(mod)
                    continue
                if not low.endswith(('.script', '.lua')):
                    continue
                try:
                    text = open(path, encoding='utf-8', errors='replace').read()
                except OSError as e:
                    print(f'! cannot read {path}: {e}', file=sys.stderr)
                    continue
                if low.endswith('.lua'):
                    # plain Lua modules (require): only the names they define count
                    if a.api:
                        lua_defined(lua_code(text), defined)
                    continue
                for _, c, joined in CON_CALL.findall(lua_code(text, keep_strings=True)):
                    if c not in cmds and not (joined and any(k.startswith(c) for k in cmds)):
                        missing_cmd[c].add(mod)
                for lib in FFI_LOAD.findall(text):
                    ffi[f'ffi.load("{lib}")'].add(mod)
                if 'ffi' in text:
                    for fn in set(FFI_CDEF_WIN.findall(text)):
                        ffi[f'FFI {fn}'].add(mod)
                for fn, arg in POPEN.findall(text):
                    shell[f'{fn}({arg.strip()[:60]}'].add(mod)
                if a.api:
                    modules.add(os.path.basename(low)[:-7])
                    code = lua_code(text)
                    lua_defined(code, defined)
                    calls += [(mod, 'ns', f'{t}.{f}') for t, f in NS_CALL.findall(code)]
                    calls += [(mod, 'method', m) for m in METHOD_CALL.findall(code)]

    missing_api = collections.defaultdict(set)   # "level.foo" / ":foo" -> mods
    if a.api:
        namespaces, eglobals, members = engine_lua_api(a.api)
        for mod, kind, name in calls:
            if kind == 'ns':
                t, f = name.split('.', 1)
                # only engine namespaces: a script module's table is the mods' own business
                if (t in namespaces and t.lower() not in modules and f not in namespaces[t]
                        and f not in defined):
                    missing_api[name].add(mod)
            elif (name not in members and name not in defined and name not in LUA_STD_METHODS
                  and name not in LUA_KEYWORDS and name not in eglobals):
                missing_api[':' + name].add(mod)

    def tag(m):
        return {True: '+', False: '-'}.get(enabled.get(m), '?')

    os.makedirs(a.out, exist_ok=True)
    findings = {
        'engine_commands': len(cmds),
        'mods_scanned': len(mods),
        'missing_console_commands': {k: sorted(v) for k, v in missing_cmd.items()},
        'ffi': {k: sorted(v) for k, v in ffi.items()},
        'shell': {k: sorted(v) for k, v in shell.items()},
        'native_libraries': {k: sorted(v) for k, v in native.items()},
        'missing_lua_api': {k: sorted(v) for k, v in missing_api.items()},
    }
    json.dump(findings, open(os.path.join(a.out, 'findings.json'), 'w'), indent=1, ensure_ascii=False)
    with open(os.path.join(a.out, 'report.md'), 'w') as r:
        r.write(f'# Mod audit\n\n{len(mods)} mods scanned, {len(cmds)} engine console commands. '
                'Mods: + enabled, - disabled, ? not in the modlist.\n')
        for title, table in (('Console commands the engine does not register', missing_cmd),
                             ('LuaJIT FFI (Windows libraries / functions)', ffi),
                             ('Shell commands from Lua', shell),
                             ('Native libraries in mods', native),
                             ('Lua API the engine does not export (--api)', missing_api)):
            r.write(f'\n## {title} ({len(table)})\n\n')
            for k, v in sorted(table.items(), key=lambda kv: (-sum(enabled.get(m) is True for m in kv[1]), -len(kv[1]), kv[0])):
                n_on = sum(enabled.get(m) is True for m in v)
                r.write(f'- `{k}` — {len(v)} mods ({n_on} enabled): ' +
                        ', '.join(f'{tag(m)}{m}' for m in sorted(v)[:6]) + (' …' if len(v) > 6 else '') + '\n')
    print(f'{len(mods)} mods; missing commands {len(missing_cmd)}, ffi {len(ffi)}, shell {len(shell)}, '
          f'native {len(native)}, lua api {len(missing_api)} -> {a.out}/report.md')


if __name__ == '__main__':
    main()
