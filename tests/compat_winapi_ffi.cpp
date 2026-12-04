// libxr_winapi.so (monolith src/Common/linux/winapi_ffi.cpp) driven the way mods drive kernel32: LuaJIT
// FFI with the Windows prototypes, including xlibs' __asm__ name redirects. Checks file search and
// attributes through Windows paths ('\', other case), directory creation, copy (never through an
// overlay link into the "mod" file), CreateFile/ReadFile/GetFinalPathNameByHandle, code page
// conversion and error codes.
//   compat_winapi_ffi <path to libxr_winapi.so> <empty scratch dir>   (exit code 0 = pass)
#include <cstdio>
#include <string>

extern "C"
{
#include <lauxlib.h>
#include <lua.h>
#include <lualib.h>
}

static const char *kTest = R"LUA(
local shim, dir = ...
local ffi = require "ffi"
ffi.cdef [[
typedef struct { uint32_t attributes; uint32_t created[2]; uint32_t accessed[2]; uint32_t written[2]; uint32_t size_high;
    uint32_t size_low; uint32_t reserved0; uint32_t reserved1; char name[260]; char short_name[14]; } xfs_find_data;
void* xfs_find_first(const char* pattern, xfs_find_data* data) __asm__("FindFirstFileA");
int xfs_find_next(void* handle, xfs_find_data* data) __asm__("FindNextFileA");
int xfs_find_close(void* handle) __asm__("FindClose");
uint32_t xfs_get_attributes(const char* path) __asm__("GetFileAttributesA");
int xfs_create_folder(const char* path, void* security) __asm__("CreateDirectoryA");
int xfs_copy_file(const char* src, const char* dest, int fail_if_exists) __asm__("CopyFileA");
int xfs_delete_file(const char* path) __asm__("DeleteFileA");
uint32_t xfs_get_drives(void) __asm__("GetLogicalDrives");
void* __stdcall CreateFileA(const char*, unsigned long, unsigned long, void*, unsigned long, unsigned long, void*);
unsigned long __stdcall GetFinalPathNameByHandleA(void*, char*, unsigned long, unsigned long);
int __stdcall ReadFile(void*, void*, unsigned long, unsigned long*, void*);
int __stdcall CloseHandle(void*);
uint32_t GetLastError(void);
int MultiByteToWideChar(uint32_t codepage, uint32_t flags, const char* src, int src_len, uint16_t* dest, int dest_len);
int WideCharToMultiByte(uint32_t, uint32_t, const uint16_t*, int, char*, int, const char*, int*);
]]
local k = ffi.load(shim)
local INVALID = ffi.cast("void*", -1)
local fails = 0
local function check(ok, what) if not ok then fails = fails + 1; print("FAIL " .. what) end end
local function write(path, text) local f = assert(io.open(path, "wb")); f:write(text); f:close() end
local function read(path) local f = io.open(path, "rb"); if not f then return nil end local t = f:read("*a"); f:close(); return t end

-- a tree like the overlay: a "mod" folder and the game folder with a link to its file
os.execute("mkdir -p '" .. dir .. "/Mod/Configs' '" .. dir .. "/Game/Configs'")
write(dir .. "/Mod/Configs/Settings.LTX", "mod text")
os.execute("ln -s '" .. dir .. "/Mod/Configs/Settings.LTX' '" .. dir .. "/Game/Configs/Settings.LTX'")
write(dir .. "/Game/Configs/other.ltx", "x")
local win = dir:gsub("/", "\\") .. "\\GAME\\configs\\"   -- Windows separators, other case

-- search with a mask, case-insensitive
local data = ffi.new("xfs_find_data")
local h = k.xfs_find_first(win .. "*.ltx", data)
check(h ~= INVALID, "FindFirstFileA found nothing")
local names = {}
if h ~= INVALID then
    repeat names[#names + 1] = ffi.string(data.name):lower() until k.xfs_find_next(h, data) == 0
    check(k.GetLastError() == 18, "FindNextFileA end: ERROR_NO_MORE_FILES")
    check(k.xfs_find_close(h) == 1, "FindClose")
end
table.sort(names)
check(table.concat(names, ",") == "other.ltx,settings.ltx", "found " .. table.concat(names, ","))
check(k.xfs_find_first(win .. "*.nothing", data) == INVALID and k.GetLastError() == 2, "no match: ERROR_FILE_NOT_FOUND")

-- attributes
check(k.xfs_get_attributes(win .. "SETTINGS.ltx") == 0x80, "file attributes")
check(bit.band(k.xfs_get_attributes(win), 0x10) ~= 0, "directory attribute")
check(k.xfs_get_attributes(win .. "missing.ltx") == 0xFFFFFFFF and k.GetLastError() == 2, "missing: INVALID_FILE_ATTRIBUTES, ERROR_FILE_NOT_FOUND")
check(k.xfs_get_attributes("C:\\Windows") == 0xFFFFFFFF, "drive paths do not exist")
check(k.xfs_get_drives() == 0, "no drive letters")

-- folders
check(k.xfs_create_folder(win .. "NewDir", nil) == 1, "CreateDirectoryA")
check(k.xfs_create_folder(win .. "newdir", nil) == 0 and k.GetLastError() == 183, "CreateDirectoryA twice: ERROR_ALREADY_EXISTS")

-- copying onto the overlay link writes the game folder's own copy; the mod file stays
check(k.xfs_copy_file(win .. "other.ltx", win .. "settings.ltx", 1) == 0 and k.GetLastError() == 80, "CopyFileA fail_if_exists")
check(k.xfs_copy_file(win .. "other.ltx", win .. "settings.ltx", 0) == 1, "CopyFileA over the link")
check(read(dir .. "/Mod/Configs/Settings.LTX") == "mod text", "the mod's file changed through the overlay link")
check(read(dir .. "/Game/Configs/Settings.LTX") == "x", "the copy did not arrive")

-- delete removes the game folder's entry only
check(k.xfs_delete_file(win .. "SETTINGS.LTX") == 1, "DeleteFileA")
check(read(dir .. "/Mod/Configs/Settings.LTX") == "mod text", "DeleteFileA reached the mod")
check(k.xfs_delete_file(win .. "settings.ltx") == 0 and k.GetLastError() == 2, "DeleteFileA missing: ERROR_FILE_NOT_FOUND")

-- CreateFileA / ReadFile / GetFinalPathNameByHandleA (JitProfiler's use: the real file behind a link)
os.execute("ln -s '" .. dir .. "/Mod/Configs/Settings.LTX' '" .. dir .. "/Game/Configs/linked.ltx'")
local fh = k.CreateFileA(win .. "LINKED.LTX", 0x80000000, 1, nil, 3, 0, nil)
check(fh ~= INVALID, "CreateFileA")
if fh ~= INVALID then
    local buf = ffi.new("char[64]")
    local got = ffi.new("unsigned long[1]")
    check(k.ReadFile(fh, buf, 64, got, nil) == 1 and ffi.string(buf, got[0]) == "mod text", "ReadFile")
    local path = ffi.new("char[1024]")
    local n = k.GetFinalPathNameByHandleA(fh, path, 1024, 0)
    check(n > 0 and ffi.string(path, n):match("/Mod/Configs/Settings%.LTX$") ~= nil, "GetFinalPathNameByHandleA " .. ffi.string(path, n))
    check(k.CloseHandle(fh) == 1, "CloseHandle")
end
check(k.CreateFileA(win .. "none.ltx", 0x80000000, 1, nil, 3, 0, nil) == INVALID and k.GetLastError() == 2,
    "CreateFileA missing: ERROR_FILE_NOT_FOUND")

-- code pages: Windows-1251 "Привет" -> UTF-16 and back
local cp1251 = "\207\240\232\226\229\242"
local wide = ffi.new("uint16_t[16]")
local wn = k.MultiByteToWideChar(1251, 0, cp1251, #cp1251, wide, 16)
check(wn == 6 and wide[0] == 0x41F and wide[5] == 0x442, "MultiByteToWideChar cp1251")
check(k.MultiByteToWideChar(65001, 0, "abc", -1, nil, 0) == 4, "MultiByteToWideChar size query with terminator")
local back = ffi.new("char[16]")
local bn = k.WideCharToMultiByte(1251, 0, wide, wn, back, 16, nil, nil)
check(bn == 6 and ffi.string(back, bn) == cp1251, "WideCharToMultiByte cp1251")

print(fails == 0 and "all checks passed" or ("FAILED " .. fails))
return fails
)LUA";

int main(int argc, char **argv)
{
    if (argc < 3)
    {
        std::printf("usage: compat_winapi_ffi <libxr_winapi.so> <empty scratch dir>\n");
        return 2;
    }
    lua_State *L = luaL_newstate();
    luaL_openlibs(L);
    if (luaL_loadbuffer(L, kTest, std::string(kTest).size(), "=compat_winapi_ffi") != 0)
    {
        std::printf("load: %s\n", lua_tostring(L, -1));
        return 1;
    }
    lua_pushstring(L, argv[1]);
    lua_pushstring(L, argv[2]);
    if (lua_pcall(L, 2, 1, 0) != 0)
    {
        std::printf("error: %s\n", lua_tostring(L, -1));
        return 1;
    }
    const int fails = int(lua_tointeger(L, -1));
    lua_close(L);
    return fails ? 1 : 0;
}
