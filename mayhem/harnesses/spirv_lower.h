// SPIR-V lowering as dxvk/the upstream dxbc_compiler tool do it (tools/dxbc_compiler.cpp).
#pragma once
#include <vector>
#include "ir/ir_builder.h"
#include "ir/ir_legalize.h"
#include "ir/passes/ir_pass_lower_io.h"
#include "spirv/spirv_builder.h"
#include "spirv/spirv_mapping.h"

namespace fuzz {
inline size_t lowerToSpirv(dxbc_spv::ir::Builder& builder) {
  using namespace dxbc_spv;
  { ir::LowerIoPass pass(builder);
    pass.lowerSampleCountToSpecConstant(0u);
    uint32_t cbv = 0u;
    pass.lowerLegacyBuiltInToCbv(ir::BuiltIn::eLegacyConstFloat, 0u, cbv++);
    pass.lowerLegacyBuiltInToCbv(ir::BuiltIn::eLegacyConstInt, 0u, cbv++);
    pass.lowerLegacyBuiltInToCbv(ir::BuiltIn::eLegacyConstBool, 0u, cbv++);
    pass.lowerLegacyBuiltInToCbv(ir::BuiltIn::eLegacyAlphaTest, 0u, cbv++);
    pass.lowerLegacyBuiltInToCbv(ir::BuiltIn::eLegacyFog, 0u, cbv++);
    pass.lowerLegacyBuiltInToCbv(ir::BuiltIn::eLegacyClipPlanes, 0u, cbv++);
    pass.lowerLegacyBuiltInToCbv(ir::BuiltIn::eLegacyPointArgs, 0u, cbv++);
    pass.lowerLegacyBuiltInToCbv(ir::BuiltIn::eLegacySamplerState, 0u, cbv++);
    pass.lowerLegacyBuiltInToCbv(ir::BuiltIn::eLegacyTextureStage, 0u, cbv++);
  }
  spirv::BasicResourceMapping mapping = { };
  spirv::SpirvBuilder::Options o = { };
  o.includeDebugNames = true;
  o.floatControls2 = false;
  o.supportedRoundModesF16 = o.supportedRoundModesF32 = o.supportedRoundModesF64 =
    ir::RoundMode::eNearestEven | ir::RoundMode::eZero;
  o.supportedDenormModesF16 = o.supportedDenormModesF32 = o.supportedDenormModesF64 =
    ir::DenormMode::eFlush | ir::DenormMode::ePreserve;
  spirv::SpirvBuilder sb(builder, mapping, o);
  sb.buildSpirvBinary();
  size_t size = 0u;
  sb.getSpirvBinary(size, nullptr);
  std::vector<char> data(size);
  sb.getSpirvBinary(size, data.data());
  return size;
}

inline dxbc_spv::ir::CompileOptions compileOptions() {
  dxbc_spv::ir::CompileOptions c = { };
  c.bufferOptions.useTypedForSparseFeedback = true;
  c.bufferIndexing.allowDynamicIndexing = true;
  c.cseOptions.relocateDescriptorLoad = true;
  c.cseOptions.resolveOverlappingLoads = true;
  c.descriptorIndexing.optimizeDescriptorIndexing = true;
  return c;
}
}
