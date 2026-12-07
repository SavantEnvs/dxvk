// dxvk's IDirect3DShaderValidator9 (src/d3d9/d3d9_shader_validator.cpp), the object the
// exported Direct3DShaderValidatorCreate9() returns (src/d3d9/d3d9_main.cpp:87 is just
// `ref(new D3D9ShaderValidator())`; the whole d3d9 DLL is not linked here). Callers
// (D3DX / games) feed it a shader one instruction at a time: Begin, Instruction(...)*, End.
//
// Input layout: the first DWORD is the version token (the validator requires it alone, as
// one 1-DWORD Instruction call); then repeated [n: 1 byte][n DWORDs] chunks, each passed as
// one Instruction(pdwInst, cdw=n) call; n is (byte & 0x1f), with 0 kept as a legal
// cdw==0 call (the validator reports it through its callback). A trailing partial chunk
// is passed with the DWORDs that are present.
#include <cstdlib>
#include <cstring>
#include <vector>
#include "d3d9_shader_validator.h"

using namespace dxvk;

// Each dxvk DLL defines the logger singleton in its *_main.cpp; this harness is the
// "DLL" here. Its constructor reads DXVK_LOG_LEVEL/DXVK_LOG_PATH, so set them first
// (static initializers run in declaration order within one translation unit).
static const int g_logEnv = (setenv("DXVK_LOG_LEVEL", "none", 1), setenv("DXVK_LOG_PATH", "none", 1), 0);
namespace dxvk { Logger Logger::s_instance("d3d9.log"); }

static HRESULT STDMETHODCALLTYPE onMessage(const char*, UINT, DWORD,
    D3D9ShaderValidatorMessage, const char*, void*) {
  return S_OK;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
  if (size < sizeof(DWORD))
    return 0;
  D3D9ShaderValidator* impl = ref(new D3D9ShaderValidator());
  IDirect3DShaderValidator9* v = impl;
  v->Begin(onMessage, nullptr, 0);

  DWORD version;
  std::memcpy(&version, data, sizeof(version));
  v->Instruction(nullptr, 0, &version, 1);

  size_t pos = sizeof(DWORD);
  std::vector<DWORD> chunk;
  while (pos < size) {
    size_t n = data[pos++] & 0x1f;
    size_t avail = (size - pos) / sizeof(DWORD);
    if (n > avail)
      n = avail;
    chunk.assign(n ? n : 1, 0);
    std::memcpy(chunk.data(), data + pos, n * sizeof(DWORD));
    pos += n * sizeof(DWORD);
    v->Instruction(nullptr, 0, n ? chunk.data() : nullptr, DWORD(n));
    if (n == 0 && avail == 0)
      break;
  }
  v->End();
  v->Release();
  return 0;
}
