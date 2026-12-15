import ctypes, sys, os
from ctypes import wintypes as W
d = ctypes.WinDLL(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'd3dcompiler_47.dll'))
class MACRO(ctypes.Structure): _fields_ = [('Name', ctypes.c_char_p), ('Definition', ctypes.c_char_p)]
class BLOB(ctypes.Structure): pass
# ID3DBlob vtable: QI, AddRef, Release, GetBufferPointer, GetBufferSize
def blob_text(p):
    if not p: return ''
    vt = ctypes.cast(ctypes.cast(p, ctypes.POINTER(ctypes.c_void_p))[0], ctypes.POINTER(ctypes.c_void_p))
    gp = ctypes.WINFUNCTYPE(ctypes.c_void_p, ctypes.c_void_p)(vt[3]); gs = ctypes.WINFUNCTYPE(ctypes.c_size_t, ctypes.c_void_p)(vt[4])
    return ctypes.string_at(gp(p), gs(p)).decode('latin1')
f = d.D3DCompileFromFile
f.argtypes = [W.LPCWSTR, ctypes.POINTER(MACRO), ctypes.c_void_p, ctypes.c_char_p, ctypes.c_char_p, W.UINT, W.UINT, ctypes.POINTER(ctypes.c_void_p), ctypes.POINTER(ctypes.c_void_p)]
f.restype = ctypes.c_long
BASE = os.environ.get("FXC_BASE") or "SM_5=1 SM_4_1=1 SMAP_size=2048 SKIN_NONE=1 USE_HWSMAP=1 USE_HWSMAP_PCF=1 FP16_FILTER=1 FP16_BLEND=1 USE_BRANCHING=1 USE_VTF=1 SUN_QUALITY=2 VECTORIZED_CODE=1 USE_SJITTER=1 SSAO_QUALITY=2 SSFX_MODEXE=1 SSFX_RAIN_QUALITY=1 SSFX_SSR_QUALITY=1 SSFX_WATER_QUALITY=1 SSFX_WATER_PARALLAX=1 SSFX_IL_QUALITY=1 SSFX_AO_QUALITY=1 SSFX_POM_REFINE=1 SSFX_TERRA_POM_REFINE=1 SSFX_SSS_DIR_QUALITY=1 SSFX_SSS_OMNI_QUALITY=1 ISAMPLE=0"
root = sys.argv[1]; names = sys.argv[2:]
extra = os.environ.get('FXC_DEFS', '')
defs = [kv.split('=', 1) for kv in (BASE + ' ' + extra).split() if kv]
arr = (MACRO * (len(defs) + 1))(*[MACRO(k.encode(), v.encode()) for k, v in defs], MACRO(None, None))
bad = 0
if names == ['ALL']:
    names = sorted(n for n in os.listdir(root) if n[-3:] in ('.vs', '.ps', '.gs', '.cs', '.hs', '.ds'))
for n in names:
    code = ctypes.c_void_p(); err = ctypes.c_void_p()
    hr = f(os.path.join(root, n), arr, ctypes.c_void_p(1), b'main', (n[-2:] + '_5_0').encode(), int(os.environ.get('FXC_FLAGS','8')), 0, ctypes.byref(code), ctypes.byref(err))
    if hr < 0:
        bad += 1
        t = blob_text(err.value); lines = [l for l in t.splitlines() if 'error' in l] or [hex(hr & 0xffffffff)] + t.splitlines()[-2:]
        print('FAIL', n, '|', ' || '.join(lines[:3])[:400])
print('files', len(names), 'failed', bad)
