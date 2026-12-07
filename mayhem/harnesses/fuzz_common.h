// Shared bits for the dxbc-spirv harnesses: a quiet logger (the library reports
// errors through util::Logger; printing every rejected input would only slow fuzzing).
#pragma once
#include <cstddef>
#include <cstdint>
#include "util/util_log.h"

namespace fuzz {
class QuietLogger : public dxbc_spv::util::Logger {
public:
  dxbc_spv::util::LogLevel getMinimumSeverity() override { return dxbc_spv::util::LogLevel::eError; }
  void message(dxbc_spv::util::LogLevel, const char*) override { }
};
}
