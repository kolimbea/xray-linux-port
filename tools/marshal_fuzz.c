/* marshal.decode robustness test (corrupt/foreign .scoc data). Build from build/monolith-mt:
** clang -O1 -g -flto=thin -fsanitize=address -I"<src>/3rd party/luajit-2/src" -I"<src>/3rd party/lua-extensions" tools/marshal_fuzz.c "<src>/3rd party/lua-extensions/lmarshal.c" ./libluajit.a -lm -ldl -o /tmp/marshal_fuzz */
/* Fuzzes marshal.decode with truncated and mutated encodings of a GAMMA-like table; every call must
** return or raise a Lua error, never crash. Also checks that a valid encoding still round-trips. */
#include <stdio.h>
#include "lua.h"
#include "lauxlib.h"
#include "lualib.h"
int luaopen_marshal(lua_State *L);
static const char *script =
"local d = { a = 1, s = 'str', t = { 1, 2, { x = true, y = { 'deep', 3.5 } } }, f = function(x) return x + 1 end }\n"
"d.self = d; d.t[4] = d.t\n"
"local enc = marshal.encode(d)\n"
"local fenc = enc\n"
"d.f = nil; enc = marshal.encode(d)\n"
"local back = marshal.decode(enc)\n"
"local fb = marshal.decode(fenc)\n"
"assert(back.s == 'str' and back.t[3].y[1] == 'deep' and back.self == back and fb.f(1) == 2, 'roundtrip')\n"
"local i = fenc:find('\\27LJ', 1, true)\n"
"local foreign = fenc:sub(1, i + 2) .. string.char(fenc:byte(i + 3) + 1) .. fenc:sub(i + 4)\n"
"local okf, msg = pcall(marshal.decode, foreign)\n"
"assert(not okf, 'foreign bytecode accepted')\n"
"print('foreign bytecode: ' .. tostring(msg))\n"
"local errors, ok = 0, 0\n"
"math.randomseed(1)\n"
"for i = 1, 200000 do\n"
"  local s = enc\n"
"  if i % 3 == 0 then s = s:sub(1, math.random(1, #s)) end\n"
"  local b = { s:byte(1, -1) }\n"
"  for k = 1, math.random(1, 4) do local p = math.random(2, #b); b[p] = math.random(0, 255) end\n"
"  s = string.char(unpack(b))\n"
"  local good = pcall(marshal.decode, s)\n"
"  if good then ok = ok + 1 else errors = errors + 1 end\n"
"end\n"
"print(string.format('roundtrip ok; fuzz: %d decoded, %d rejected with an error, no crash', ok, errors))\n";
int main(void) {
  lua_State *L = luaL_newstate();
  luaL_openlibs(L);
  luaopen_marshal(L);
  if (luaL_dostring(L, script)) { printf("lua error: %s\n", lua_tostring(L, -1)); return 1; }
  return 0;
}
