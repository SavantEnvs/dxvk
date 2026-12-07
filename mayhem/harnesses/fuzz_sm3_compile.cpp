// D3D9 (SM1-3) shader bytecode -> dxbc-spirv IR -> legalized IR -> SPIR-V.
// This is the path D3D9 CreateVertexShader/CreatePixelShader bytes take in dxvk
// (src/d3d9/d3d9_shader.cpp, sm3::Converter), mirroring tools/dxbc_compiler.cpp.
#include "fuzz_common.h"
#include "spirv_lower.h"
#include "ir/ir_legalize.h"
#include "sm3/sm3_converter.h"
#include "util/util_byte_stream.h"

static fuzz::QuietLogger g_logger;

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
  using namespace dxbc_spv;
  util::ByteReader reader(data, size);
  ir::Builder builder;
  sm3::Converter::Options opts = { };
  opts.includeDebugNames = true;
  sm3::Converter converter(reader, opts);
  if (!converter.convertShader(builder))
    return 0;
  ir::legalizeIr(builder, fuzz::compileOptions());
  fuzz::lowerToSpirv(builder);
  return 0;
}
