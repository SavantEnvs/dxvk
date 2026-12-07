// Serialized dxbc-spirv IR (the payload dxvk stores in its on-disk shader cache and
// reads back in src/dxvk/dxvk_shader_ir.cpp) -> ir::Deserializer -> ir::Disassembler.
#include <sstream>
#include "fuzz_common.h"
#include "ir/ir_builder.h"
#include "ir/ir_disasm.h"
#include "ir/ir_serialize.h"

static fuzz::QuietLogger g_logger;

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
  using namespace dxbc_spv;
  ir::Deserializer deserializer(data, size);
  ir::Builder builder;
  if (!deserializer.deserialize(builder))
    return 0;
  ir::Disassembler::Options o = { };
  o.resolveConstants = true;
  o.resolveDescriptorLoads = true;
  o.coloredOutput = false;
  std::ostringstream out;
  ir::Disassembler(builder, o).disassemble(out);
  return 0;
}
