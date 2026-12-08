#include "ps2_core.h"
#include <algorithm>
#include <cstring>
#include <fstream>
#include <sstream>

Ps2Core::Ps2Core() : eeRam(32 * 1024 * 1024, 0) {
    gpr[29] = 0x01FFF000; // Baslangic stack pointer (SP)
}

bool Ps2Core::loadBios(const std::string& path) {
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file.is_open()) return false;
    auto size = file.tellg();
    if (size <= 0) return false;
    biosRom.resize(static_cast<size_t>(size));
    file.seekg(0);
    file.read(reinterpret_cast<char*>(biosRom.data()), size);

    // BIOS'un ilk 256 KB kismini reset penceresine kopyala
    size_t copyLen = std::min<size_t>(biosRom.size(), 256 * 1024);
    std::memcpy(eeRam.data(), biosRom.data(), copyLen);

    pc = 0x00000000;
    instCount = 0;
    biosLoaded = true;
    return true;
}

std::string Ps2Core::parseSystemCnfFromIso(const std::string& path) const {
    std::ifstream file(path, std::ios::binary);
    if (!file.is_open()) return "Okunamadi";

    // Ilk 2 MB icinde SYSTEM.CNF aramasi (ISO9660 sektor taramasi)
    const size_t scanLimit = 2 * 1024 * 1024;
    std::string buf(scanLimit, '\0');
    file.read(buf.data(), static_cast<std::streamsize>(scanLimit));
    std::streamsize got = file.gcount();
    if (got <= 0) return "Bos ISO";
    buf.resize(static_cast<size_t>(got));

    auto pos = buf.find("BOOT2");
    if (pos == std::string::npos) return "BOOT2 bulunamadi";

    auto endPos = buf.find_first_of("\r\n", pos);
    std::string line = (endPos == std::string::npos)
                           ? buf.substr(pos)
                           : buf.substr(pos, endPos - pos);
    return line;
}

bool Ps2Core::loadGameImage(const std::string& path) {
    auto pos = path.find_last_of("/\\");
    loadedRomName = (pos == std::string::npos) ? path : path.substr(pos + 1);
    bootExecutable = parseSystemCnfFromIso(path);
    return !loadedRomName.empty();
}

void Ps2Core::setSettings(const Ps2Settings& s) {
    settings = s;
}

void Ps2Core::setVirtualInput(uint32_t buttonMask, float lx, float ly) {
    (void)lx;
    (void)ly;
    padMask = buttonMask;
}

uint32_t Ps2Core::read32(uint32_t addr) const {
    uint32_t phys = addr & 0x01FFFFFFu;
    if (phys + 3 >= eeRam.size()) return 0;
    return static_cast<uint32_t>(eeRam[phys]) |
           (static_cast<uint32_t>(eeRam[phys + 1]) << 8) |
           (static_cast<uint32_t>(eeRam[phys + 2]) << 16) |
           (static_cast<uint32_t>(eeRam[phys + 3]) << 24);
}

void Ps2Core::write32(uint32_t addr, uint32_t val) {
    uint32_t phys = addr & 0x01FFFFFFu;
    if (phys + 3 >= eeRam.size()) return;
    eeRam[phys]     = static_cast<uint8_t>(val & 0xFFu);
    eeRam[phys + 1] = static_cast<uint8_t>((val >> 8) & 0xFFu);
    eeRam[phys + 2] = static_cast<uint8_t>((val >> 16) & 0xFFu);
    eeRam[phys + 3] = static_cast<uint8_t>((val >> 24) & 0xFFu);
}

void Ps2Core::stepInstruction() {
    uint32_t op = read32(pc);
    uint32_t opcode = (op >> 26) & 0x3Fu;
    uint32_t rs = (op >> 21) & 0x1Fu;
    uint32_t rt = (op >> 16) & 0x1Fu;
    int32_t simm = static_cast<int16_t>(op & 0xFFFFu);
    uint32_t uimm = op & 0xFFFFu;
    uint32_t target = op & 0x03FFFFFFu;

    uint32_t nextPc = pc + 4;

    switch (opcode) {
        case 0x09: // ADDIU rt, rs, simm
            if (rt != 0) gpr[rt] = static_cast<uint32_t>(static_cast<int32_t>(gpr[rs]) + simm);
            break;
        case 0x0D: // ORI rt, rs, uimm
            if (rt != 0) gpr[rt] = gpr[rs] | uimm;
            break;
        case 0x0F: // LUI rt, uimm
            if (rt != 0) gpr[rt] = uimm << 16;
            break;
        case 0x23: // LW rt, simm(rs)
            if (rt != 0) gpr[rt] = read32(static_cast<uint32_t>(static_cast<int32_t>(gpr[rs]) + simm));
            break;
        case 0x2B: // SW rt, simm(rs)
            write32(static_cast<uint32_t>(static_cast<int32_t>(gpr[rs]) + simm), gpr[rt]);
            break;
        case 0x02: // J target
            nextPc = (nextPc & 0xF0000000u) | (target << 2);
            break;
        case 0x03: // JAL target
            gpr[31] = nextPc + 4;
            nextPc = (nextPc & 0xF0000000u) | (target << 2);
            break;
        default:
            break;
    }

    gpr[0] = 0;
    pc = nextPc;
    instCount++;
}

std::string Ps2Core::stepFrame() {
    frameCount++;
    // Frame basina 128 MIPS adimi kostur
    for (int i = 0; i < 128; ++i) {
        stepInstruction();
    }

    std::ostringstream out;
    out << "Frame: " << frameCount
        << " | Inst: " << instCount
        << " | PC: 0x" << std::hex << pc << std::dec
        << " | Scale: " << settings.internalScale << "x"
        << " | FPS: " << settings.fpsCap
        << " | Pad: " << padMask;
    return out.str();
}

std::string Ps2Core::getStatus() const {
    std::ostringstream out;
    out << "BIOS: " << (biosLoaded ? "Yuklu" : "Yok")
        << " | Oyun: " << loadedRomName
        << " | " << bootExecutable
        << " | Backend: " << (settings.vulkanEnabled ? "Vulkan" : "CPU");
    return out.str();
}
