// Builds a minimal, copyright-free iNES ROM (mapper 0, NROM-128).
#pragma once

#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <vector>

// Returns a complete iNES file: 1x16 KB PRG, 1x8 KB CHR and a 6502 program at
// $C000 that runs with PPU rendering disabled, so the frame shows palette
// entry $3F00. It polls controller 1 A once per frame and writes
// palette[$3F00] = $16 (red) when A is down, $21 (light blue) otherwise.
//
// Program and the addresses the emitter produces:
//   $C000 reset:   SEI
//   $C001          CLD
//   $C002          LDX #$FF
//   $C004          TXS
//   $C005          LDA #$00
//   $C007          STA $2000        ; NMI off
//   $C00A          STA $2001        ; rendering off
//   $C00D vw1:     BIT $2002
//   $C010          BPL vw1
//   $C012 vw2:     BIT $2002
//   $C015          BPL vw2
//   $C017 main:    LDA #$01         ; strobe controller 1
//   $C019          STA $4016
//   $C01C          LDA #$00
//   $C01E          STA $4016
//   $C021          LDA $4016        ; first read = A in bit 0
//   $C024          AND #$01
//   $C026          BEQ notA
//   $C028          LDX #$16         ; red
//   $C02A          JMP setc
//   $C02D notA:    LDX #$21         ; light blue
//   $C02F setc:    BIT $2002        ; also vw3
//   $C032          BPL vw3
//   $C034          LDA $2002        ; reset address latch
//   $C037          LDA #$3F
//   $C039          STA $2006
//   $C03C          LDA #$00
//   $C03E          STA $2006
//   $C041          STX $2007        ; palette[0] = X
//   $C044          LDA #$00
//   $C046          STA $2006
//   $C049          STA $2006        ; v out of palette range
//   $C04C          JMP main
//   $C04F nmi_irq: RTI
inline std::vector<uint8_t> konsolos_test_nes_rom()
{
    constexpr std::size_t kPrgSize = 16 * 1024;
    constexpr std::size_t kChrSize = 8 * 1024;
    constexpr std::uint16_t kOrigin = 0xC000;

    std::vector<uint8_t> prg(kPrgSize, 0xEA);  // NOP fill
    std::uint16_t pc = kOrigin;

    std::unordered_map<std::string, std::uint16_t> labels;

    struct BranchFixup {
        std::size_t operand;   // index of the int8 offset inside prg
        std::uint16_t from;    // address of the branch opcode
        std::string label;
    };
    struct JumpFixup {
        std::size_t operand;   // index of the low byte inside prg
        std::string label;
    };
    std::vector<BranchFixup> branches;
    std::vector<JumpFixup> jumps;

    auto op = [&](std::uint8_t byte) {
        prg.at(static_cast<std::size_t>(pc - kOrigin)) = byte;
        ++pc;
    };
    auto imm = [&](std::uint8_t opcode, std::uint8_t value) {
        op(opcode);
        op(value);
    };
    auto abs_ = [&](std::uint8_t opcode, std::uint16_t addr) {
        op(opcode);
        op(static_cast<std::uint8_t>(addr & 0xFF));
        op(static_cast<std::uint8_t>(addr >> 8));
    };
    auto label = [&](const std::string& name) { labels[name] = pc; };
    auto branch = [&](std::uint8_t opcode, const std::string& name) {
        const std::uint16_t from = pc;
        op(opcode);
        op(0x00);
        branches.push_back(BranchFixup{static_cast<std::size_t>(from - kOrigin) + 1, from, name});
    };
    auto jmp = [&](const std::string& name) {
        const std::uint16_t from = pc;
        op(0x4C);
        op(0x00);
        op(0x00);
        jumps.push_back(JumpFixup{static_cast<std::size_t>(from - kOrigin) + 1, name});
    };

    // reset
    label("reset");
    op(0x78);                 // SEI
    op(0xD8);                 // CLD
    imm(0xA2, 0xFF);          // LDX #$FF
    op(0x9A);                 // TXS
    imm(0xA9, 0x00);          // LDA #$00
    abs_(0x8D, 0x2000);       // STA $2000     ; NMI off
    abs_(0x8D, 0x2001);       // STA $2001     ; rendering off

    label("vw1");             // wait for vblank to end
    abs_(0x2C, 0x2002);       // BIT $2002
    branch(0x10, "vw1");      // BPL vw1

    label("vw2");             // wait for next vblank
    abs_(0x2C, 0x2002);       // BIT $2002
    branch(0x10, "vw2");      // BPL vw2

    label("main");
    imm(0xA9, 0x01);          // LDA #$01      ; strobe controller 1
    abs_(0x8D, 0x4016);       // STA $4016
    imm(0xA9, 0x00);          // LDA #$00
    abs_(0x8D, 0x4016);       // STA $4016
    abs_(0xAD, 0x4016);       // LDA $4016     ; first read = A in bit 0
    imm(0x29, 0x01);          // AND #$01
    branch(0xF0, "notA");     // BEQ notA
    imm(0xA2, 0x16);          // LDX #$16      ; red
    jmp("setc");              // JMP setc

    label("notA");
    imm(0xA2, 0x21);          // LDX #$21      ; light blue

    label("setc");
    label("vw3");             // wait for vblank to end
    abs_(0x2C, 0x2002);       // BIT $2002
    branch(0x10, "vw3");      // BPL vw3

    abs_(0xAD, 0x2002);       // LDA $2002     ; reset address latch
    imm(0xA9, 0x3F);          // LDA #$3F
    abs_(0x8D, 0x2006);       // STA $2006
    imm(0xA9, 0x00);          // LDA #$00
    abs_(0x8D, 0x2006);       // STA $2006
    abs_(0x8E, 0x2007);       // STX $2007     ; palette[0] = X
    imm(0xA9, 0x00);          // LDA #$00
    abs_(0x8D, 0x2006);       // STA $2006
    abs_(0x8D, 0x2006);       // STA $2006     ; v out of palette range
    jmp("main");              // JMP main

    label("nmi_irq");
    op(0x40);                 // RTI

    // Resolve fixups.
    auto address = [&](const std::string& name) {
        const auto it = labels.find(name);
        if (it == labels.end())
            throw std::logic_error("nes_rom: unknown label: " + name);
        return it->second;
    };

    for (const BranchFixup& f : branches) {
        const int offset = static_cast<int>(address(f.label)) - (static_cast<int>(f.from) + 2);
        if (offset < -128 || offset > 127)
            throw std::logic_error("nes_rom: branch out of range: " + f.label);
        prg.at(f.operand) = static_cast<std::uint8_t>(static_cast<std::int8_t>(offset));
    }
    for (const JumpFixup& f : jumps) {
        const std::uint16_t target = address(f.label);
        prg.at(f.operand) = static_cast<std::uint8_t>(target & 0xFF);
        prg.at(f.operand + 1) = static_cast<std::uint8_t>(target >> 8);
    }

    auto setVector = [&](std::size_t at, std::uint16_t addr) {
        prg.at(at) = static_cast<std::uint8_t>(addr & 0xFF);
        prg.at(at + 1) = static_cast<std::uint8_t>(addr >> 8);
    };
    setVector(0x3FFA, address("nmi_irq"));  // NMI
    setVector(0x3FFC, address("reset"));   // RESET
    setVector(0x3FFE, address("nmi_irq")); // IRQ

    std::vector<uint8_t> rom;
    rom.reserve(16 + kPrgSize + kChrSize);

    // iNES header
    rom.push_back('N');
    rom.push_back('E');
    rom.push_back('S');
    rom.push_back(0x1A);
    rom.push_back(0x01);  // 1 x 16 KB PRG
    rom.push_back(0x01);  // 1 x 8 KB CHR
    rom.push_back(0x00);  // flags6: mapper 0, horizontal mirroring
    rom.push_back(0x00);  // flags7
    for (int i = 0; i < 8; ++i)
        rom.push_back(0x00);  // flags8-15

    rom.insert(rom.end(), prg.begin(), prg.end());

    // CHR bank: 8 KB of zeros (never fetched with rendering off)
    rom.insert(rom.end(), kChrSize, 0x00);

    return rom;
}
