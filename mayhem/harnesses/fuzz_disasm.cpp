// Shader disassembly: DXBC container + signatures + interface chunk + SM4/5 code, or
// SM1-3 tokens + CTAB comment, exactly as tools/dxbc_disasm.cpp walks them, printed to
// a string stream instead of stdout.
#include <sstream>
#include "fuzz_common.h"
#include "dxbc/dxbc_container.h"
#include "dxbc/dxbc_disasm.h"
#include "dxbc/dxbc_interface.h"
#include "dxbc/dxbc_parser.h"
#include "dxbc/dxbc_signature.h"
#include "sm3/sm3_disasm.h"
#include "sm3/sm3_parser.h"
#include "util/util_byte_stream.h"

using namespace dxbc_spv;
static fuzz::QuietLogger g_logger;

static bool printSignature(std::ostream& out, util::ByteReader reader) {
  if (!reader) return true;
  dxbc::Signature sig(reader);
  if (!sig) return false;
  out << sig << std::endl;
  return true;
}

static bool printInterface(std::ostream& out, util::ByteReader reader) {
  if (!reader) return true;
  dxbc::InterfaceChunk iface(reader);
  if (!iface) return false;
  out << iface << std::endl;
  return true;
}

static bool printCode(std::ostream& out, util::ByteReader reader) {
  if (!reader) return true;
  dxbc::Parser parser(reader);
  dxbc::Disassembler::Options options = { };
  options.lineNumbers = true;
  options.indent = true;
  dxbc::Disassembler disasm(options, parser.getShaderInfo());
  out << parser.getShaderInfo() << ":" << std::endl;
  while (parser) {
    auto op = parser.parseInstruction();
    if (!op) return false;
    disasm.disassembleOp(out, op);
    out << std::endl;
  }
  return true;
}

static bool printCodeSM3(std::ostream& out, util::ByteReader reader) {
  if (!reader) return true;
  sm3::Parser parser(reader);
  sm3::Disassembler::Options options = { };
  options.lineNumbers = true;
  options.indent = true;
  sm3::ConstantTable ctab;
  sm3::Disassembler disasm(options, parser.getShaderInfo());
  out << parser.getShaderInfo() << ":" << std::endl;
  while (parser) {
    auto op = parser.parseInstruction();
    if (op.getOpCode() == sm3::OpCode::eComment) {
      if (!ctab) {
        auto ctabReader = util::ByteReader(op.getCommentData(), op.getCommentDataSize());
        ctab = sm3::ConstantTable(ctabReader);
      }
      continue;
    }
    if (!op) return false;
    disasm.disassembleOp(out, op, ctab);
    out << std::endl;
  }
  return true;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
  util::ByteReader reader(data, size);
  std::ostringstream out;
  if (dxbc::Container::checkFourCC(reader)) {
    dxbc::Container container(reader);
    printSignature(out, container.getInputSignatureChunk()) &&
      printSignature(out, container.getOutputSignatureChunk()) &&
      printSignature(out, container.getPatchConstantSignatureChunk()) &&
      printInterface(out, container.getInterfaceChunk()) &&
      printCode(out, container.getCodeChunk());
    return 0;
  }
  printCodeSM3(out, reader);
  return 0;
}
