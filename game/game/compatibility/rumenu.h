#pragma once

#include <optional>
#include <zenkit/DaedalusScript.hh>
#include <zenkit/Stream.hh>

namespace Archolos {

// The Russian translation wraps MENU_MAIN to add credits. The original constructor
// still exists in the bytecode but no symbol points to it. Restore only that BL
// target as a prototype so ZenKit executes both bodies in the same menu context.
inline std::optional<zenkit::DaedalusScript> restoreMenuPrototype(const zenkit::DaedalusScript& script, zenkit::Read& input) {
  using namespace zenkit;
  auto main = script.find_symbol_by_name("MENU_MAIN");
  auto base = script.find_symbol_by_name("C_MENU_DEF");
  auto cls  = script.find_symbol_by_name("C_MENU");
  if(!main || !base || !cls || !script.find_symbol_by_name("MENUITEM_RU_CREDIT_VERSION"))
    return std::nullopt;

  input.seek(0, Whence::BEG);
  auto version = input.read_ubyte();
  auto count = input.read_uint();
  if(version!='2' || count!=script.symbols().size())
    return std::nullopt;
  input.seek(4*count, Whence::CUR);
  for(uint32_t i=0; i<count; ++i) {
    DaedalusSymbol symbol;
    symbol.load(&input);
    }
  const size_t codeOffset = input.tell();
  const auto size = input.read_uint();
  if(size<5 || main->address()>size-5)
    return std::nullopt;
  const auto call = script.instruction_at(main->address());
  if(call.op!=DaedalusOpcode::BL || call.address>=main->address() ||
     call.address>size-5 || script.find_symbol_by_address(call.address))
    return std::nullopt;
  const auto parent = script.instruction_at(call.address);
  if(parent.op!=DaedalusOpcode::BL || parent.address!=base->address())
    return std::nullopt;

  // Append a symbol without shifting existing indices or modifying the archive.
  std::vector<std::byte> bytes;
  auto out = Write::to(&bytes);
  out->write_ubyte(version);
  out->write_uint(count+1);
  input.seek(5, Whence::BEG);
  std::vector<std::byte> data(codeOffset-5);
  if(input.read(data.data(),data.size())!=data.size())
    throw std::runtime_error("Truncated MENU.DAT symbol table");
  out->write_uint(count); // extra sort-table entry (ZenKit skips the sort table)
  out->write(data.data(),data.size());
  out->write_uint(1);
  out->write_line("$ARCHOLOS_MENU_BASE");
  out->write_uint(0);
  out->write_uint(uint32_t(DaedalusDataType::PROTOTYPE)<<12);
  for(int i=0; i<5; ++i)
    out->write_uint(0); // source location
  out->write_uint(call.address);
  out->write_uint(cls->index());
  data.resize(size_t(size)+4);
  if(input.read(data.data(),data.size())!=data.size())
    throw std::runtime_error("Truncated MENU.DAT code");
  out->write(data.data(),data.size());
  auto fixed = Read::from(&bytes);
  DaedalusScript restored;
  restored.load(fixed.get());
  return restored;
  }
}
