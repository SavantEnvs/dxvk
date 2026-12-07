// D3D10/11 DXBC container -> dxbc_spv::dxbc::compileShaderToLegalizedIr -> SPIR-V.
// The API dxvk's D3D11 shader creation uses (src/d3d11/d3d11_shader.cpp), with the
// same converter options it sets.
#include "fuzz_common.h"
#include "spirv_lower.h"
#include "dxbc/dxbc_api.h"

static fuzz::QuietLogger g_logger;

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
  using namespace dxbc_spv;
  dxbc::Converter::Options opts = { };
  opts.name = "fuzz";
  opts.includeDebugNames = true;
  opts.boundCheckShaderIo = true;
  auto builder = dxbc::compileShaderToLegalizedIr(data, size, opts, fuzz::compileOptions());
  if (!builder)
    return 0;
  fuzz::lowerToSpirv(*builder);
  return 0;
}
