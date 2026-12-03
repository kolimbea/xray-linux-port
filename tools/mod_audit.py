#!/usr/bin/env python3
"""Mod compatibility audit: what mods expect from the engine that this port does not provide.

Reads every mod folder of an MO2 install (enabled or not; the install is only read) and the engine
sources, then reports per finding the mods that use it:
  - console commands run from scripts (get_console():execute / exec_console_cmd) that the engine does
    not register;
  - Windows-only calls from Lua: LuaJIT FFI libraries (ffi.load, ffi.C with kernel32/user32 names),
    io.popen / os.execute command lines;
  - native libraries shipped in a mod (.dll / .asi), which cannot load on Linux.

Usage: mod_audit.py [--engine SRC] [--mods MODS_DIR] [--modlist modlist.txt] [--out DIR]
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
CON_CALL = re.compile(r'(?:get_console\(\)\s*:\s*execute|exec_console_cmd)\s*\(\s*(["\'])\s*([A-Za-z_][A-Za-z0-9_]*)')
FFI_LOAD = re.compile(r'ffi\s*\.\s*load\s*\(\s*["\']([^"\']+)["\']')
FFI_CDEF_WIN = re.compile(r'\b(GetAsyncKeyState|GetKeyState|MessageBox[AW]?|GetModuleHandle[AW]?|ShellExecute[AW]?|'
                          r'GetTickCount|QueryPerformanceCounter|Sleep|GetCursorPos|SetCursorPos|'
                          r'OpenClipboard|GetClipboardData|CreateFile[AW]?|GetSystemMetrics)\s*\(')
POPEN = re.compile(r'\b(io\.popen|os\.execute)\s*\(\s*([^)\n]{0,120})')
NATIVE_EXT = ('.dll', '.asi')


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
    ap.add_argument('--mods', default=os.path.expanduser('~/Games/gamma/gamma/mods'))
    ap.add_argument('--modlist', default=os.path.expanduser('~/Games/gamma/gamma/profiles/G.A.M.M.A/modlist.txt'))
    ap.add_argument('--out', default=os.path.join(ROOT, 'build/modaudit'))
    a = ap.parse_args()

    cmds = engine_commands(a.engine)
    if not cmds:
        sys.exit(f'no console commands found under {a.engine}')
    enabled = read_modlist(a.modlist)

    missing_cmd = collections.defaultdict(set)   # command -> mods
    ffi = collections.defaultdict(set)           # "ffi.load(x)" / "FFI GetAsyncKeyState" -> mods
    shell = collections.defaultdict(set)         # "io.popen(...)" -> mods
    native = collections.defaultdict(set)        # file -> mods
    mods = sorted(m for m in os.listdir(a.mods) if os.path.isdir(os.path.join(a.mods, m)))
    for mod in mods:
        base = os.path.join(a.mods, mod)
        for d, _, files in os.walk(base):
            for f in files:
                low = f.lower()
                path = os.path.join(d, f)
                if low.endswith(NATIVE_EXT):
                    native[os.path.relpath(path, base)].add(mod)
                    continue
                if not low.endswith('.script'):
                    continue
                try:
                    text = open(path, encoding='utf-8', errors='replace').read()
                except OSError as e:
                    print(f'! cannot read {path}: {e}', file=sys.stderr)
                    continue
                for _, c in CON_CALL.findall(text):
                    if c not in cmds:
                        missing_cmd[c].add(mod)
                for lib in FFI_LOAD.findall(text):
                    ffi[f'ffi.load("{lib}")'].add(mod)
                if 'ffi' in text:
                    for fn in set(FFI_CDEF_WIN.findall(text)):
                        ffi[f'FFI {fn}'].add(mod)
                for fn, arg in POPEN.findall(text):
                    shell[f'{fn}({arg.strip()[:60]}'].add(mod)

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
    }
    json.dump(findings, open(os.path.join(a.out, 'findings.json'), 'w'), indent=1, ensure_ascii=False)
    with open(os.path.join(a.out, 'report.md'), 'w') as r:
        r.write(f'# Mod audit\n\n{len(mods)} mods scanned, {len(cmds)} engine console commands. '
                'Mods: + enabled, - disabled, ? not in the modlist.\n')
        for title, table in (('Console commands the engine does not register', missing_cmd),
                             ('LuaJIT FFI (Windows libraries / functions)', ffi),
                             ('Shell commands from Lua', shell),
                             ('Native libraries in mods', native)):
            r.write(f'\n## {title} ({len(table)})\n\n')
            for k, v in sorted(table.items(), key=lambda kv: (-sum(enabled.get(m) is True for m in kv[1]), -len(kv[1]), kv[0])):
                n_on = sum(enabled.get(m) is True for m in v)
                r.write(f'- `{k}` — {len(v)} mods ({n_on} enabled): ' +
                        ', '.join(f'{tag(m)}{m}' for m in sorted(v)[:6]) + (' …' if len(v) > 6 else '') + '\n')
    print(f'{len(mods)} mods; missing commands {len(missing_cmd)}, ffi {len(ffi)}, shell {len(shell)}, '
          f'native {len(native)} -> {a.out}/report.md')


if __name__ == '__main__':
    main()
