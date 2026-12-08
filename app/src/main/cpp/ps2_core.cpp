#include "ps2_core.h"
#include <vulkan/vulkan.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <sstream>

Ps2Core::Ps2Core()
    : eeRam(32 * 1024 * 1024, 0),
      iopRam(2 * 1024 * 1024, 0),
      gsFb(GS_W * GS_H, 0xFF101820u) {
    gpr[29] = 0x01FFF000;
    cop0[12] = 0x10000000u;
    cop0[15] = 0x00002E20u;
}

void Ps2Core::clearGsFramebuffer(uint32_t rgba) {
    std::fill(gsFb.begin(), gsFb.end(), rgba);
    gsDrawnPixels = 0;
}

void Ps2Core::drawGsRect(int x0, int y0, int w, int h, uint32_t rgba) {
    int xStart = std::max(0, x0);
    int yStart = std::max(0, y0);
    int xEnd = std::min(GS_W, x0 + w);
    int yEnd = std::min(GS_H, y0 + h);
    for (int y = yStart; y < yEnd; ++y) {
        for (int x = xStart; x < xEnd; ++x) {
            gsFb[static_cast<size_t>(y * GS_W + x)] = rgba;
            gsDrawnPixels++;
        }
    }
    gifPacketCount++;
}

bool Ps2Core::scanElfInBuffer(const std::string& buf, uint32_t& outEntry) const {
    if (buf.size() < 0x1C) return false;
    for (size_t i = 0; i + 0x1B < buf.size(); ++i) {
        if (static_cast<uint8_t>(buf[i]) == 0x7Fu &&
            buf[i + 1] == 'E' &&
            buf[i + 2] == 'L' &&
            buf[i + 3] == 'F') {
            outEntry = static_cast<uint32_t>(static_cast<uint8_t>(buf[i + 0x18])) |
                       (static_cast<uint32_t>(static_cast<uint8_t>(buf[i + 0x19])) << 8) |
                       (static_cast<uint32_t>(static_cast<uint8_t>(buf[i + 0x1A])) << 16) |
                       (static_cast<uint32_t>(static_cast<uint8_t>(buf[i + 0x1B])) << 24);
            return true;
        }
    }
    return false;
}

bool Ps2Core::loadBios(const std::string& path) {
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file.is_open()) return false;
    auto size = file.tellg();
    if (size <= 0) return false;
    biosRom.resize(static_cast<size_t>(size));
    file.seekg(0);
    file.read(reinterpret_cast<char*>(biosRom.data()), size);

    size_t copyLen = std::min<size_t>(biosRom.size(), 256 * 1024);
    std::memcpy(eeRam.data(), biosRom.data(), copyLen);

    size_t iopCopy = std::min<size_t>(biosRom.size(), 512 * 1024);
    std::memcpy(iopRam.data(), biosRom.data(), iopCopy);

    pc = 0x00000000;
    instCount = 0;
    biosLoaded = true;
    return true;
}

std::string Ps2Core::parseSystemCnfFromIso(const std::string& path) const {
    std::ifstream file(path, std::ios::binary);
    if (!file.is_open()) return "Okunamadi";

    const size_t scanLimit = 2 * 1024 * 1024;
    std::string buf(scanLimit, '\0');
    file.read(buf.data(), static_cast<std::streamsize>(scanLimit));
    std::streamsize got = file.gcount();
    if (got <= 0) return "Bos ISO";
    buf.resize(static_cast<size_t>(got));

    auto pos = buf.find("BOOT2");
    if (pos == std::string::npos) return "BOOT2 bulunamadi";

    auto endPos = buf.find_first_of("\r\n", pos);
    return (endPos == std::string::npos) ? buf.substr(pos) : buf.substr(pos, endPos - pos);
}

bool Ps2Core::loadGameImage(const std::string& path) {
    auto pos = path.find_last_of("/\\");
    loadedRomName = (pos == std::string::npos) ? path : path.substr(pos + 1);
    bootExecutable = parseSystemCnfFromIso(path);
    elfDetected = false;
    elfEntry = 0;

    std::ifstream file(path, std::ios::binary);
    if (file.is_open()) {
        const size_t scanLimit = 4 * 1024 * 1024;
        std::string buf(scanLimit, '\0');
        file.read(buf.data(), static_cast<std::streamsize>(scanLimit));
        std::streamsize got = file.gcount();
        if (got > 0) {
            buf.resize(static_cast<size_t>(got));
            elfDetected = scanElfInBuffer(buf, elfEntry);
        }
    }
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

bool Ps2Core::initVulkan(void* nativeWindowPtr) {
    (void)nativeWindowPtr;
    if (!settings.vulkanEnabled) {
        vulkanReady = false;
        return false;
    }

    VkApplicationInfo appInfo{};
    appInfo.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
    appInfo.pApplicationName = "PS2Hub";
    appInfo.applicationVersion = VK_MAKE_VERSION(0, 1, 0);
    appInfo.pEngineName = "PS2Core";
    appInfo.engineVersion = VK_MAKE_VERSION(0, 1, 0);
    appInfo.apiVersion = VK_API_VERSION_1_1;

    VkInstanceCreateInfo createInfo{};
    createInfo.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
    createInfo.pApplicationInfo = &appInfo;

    VkInstance instance = VK_NULL_HANDLE;
    VkResult res = vkCreateInstance(&createInfo, nullptr, &instance);
    if (res == VK_SUCCESS && instance != VK_NULL_HANDLE) {
        vkDestroyInstance(instance, nullptr);
        vulkanReady = true;
        return true;
    }
    vulkanReady = false;
    return false;
}

bool Ps2Core::isVulkanReady() const {
    return vulkanReady;
}

uint8_t Ps2Core::read8(uint32_t addr) const {
    if (addr >= 0x1C000000u && addr < 0x1C200000u) {
        uint32_t off = addr - 0x1C000000u;
        return (off < iopRam.size()) ? iopRam[off] : 0;
    }
    uint32_t phys = addr & 0x01FFFFFFu;
    return (phys < eeRam.size()) ? eeRam[phys] : 0;
}

uint16_t Ps2Core::read16(uint32_t addr) const {
    return static_cast<uint16_t>(read8(addr)) |
           (static_cast<uint16_t>(read8(addr + 1)) << 8);
}

uint32_t Ps2Core::read32(uint32_t addr) const {
    return static_cast<uint32_t>(read8(addr)) |
           (static_cast<uint32_t>(read8(addr + 1)) << 8) |
           (static_cast<uint32_t>(read8(addr + 2)) << 16) |
           (static_cast<uint32_t>(read8(addr + 3)) << 24);
}

void Ps2Core::write8(uint32_t addr, uint8_t val) {
    if (addr >= 0x1C000000u && addr < 0x1C200000u) {
        uint32_t off = addr - 0x1C000000u;
        if (off < iopRam.size()) iopRam[off] = val;
        return;
    }
    uint32_t phys = addr & 0x01FFFFFFu;
    if (phys < eeRam.size()) eeRam[phys] = val;
}

void Ps2Core::write16(uint32_t addr, uint16_t val) {
    write8(addr, static_cast<uint8_t>(val & 0xFFu));
    write8(addr + 1, static_cast<uint8_t>((val >> 8) & 0xFFu));
}

void Ps2Core::write32(uint32_t addr, uint32_t val) {
    write8(addr, static_cast<uint8_t>(val & 0xFFu));
    write8(addr + 1, static_cast<uint8_t>((val >> 8) & 0xFFu));
    write8(addr + 2, static_cast<uint8_t>((val >> 16) & 0xFFu));
    write8(addr + 3, static_cast<uint8_t>((val >> 24) & 0xFFu));
}

static float bitsToFloat(uint32_t v) {
    float f = 0.0f;
    std::memcpy(&f, &v, sizeof(float));
    return f;
}

static uint32_t floatToBits(float f) {
    uint32_t v = 0;
    std::memcpy(&v, &f, sizeof(float));
    return v;
}

void Ps2Core::stepInstruction() {
    uint32_t op = read32(pc);
    uint32_t opcode = (op >> 26) & 0x3Fu;
    uint32_t rs = (op >> 21) & 0x1Fu;
    uint32_t rt = (op >> 16) & 0x1Fu;
    uint32_t rd = (op >> 11) & 0x1Fu;
    uint32_t sa = (op >> 6) & 0x1Fu;
    uint32_t funct = op & 0x3Fu;
    int32_t simm = static_cast<int16_t>(op & 0xFFFFu);
    uint32_t uimm = op & 0xFFFFu;
    uint32_t target = op & 0x03FFFFFFu;

    uint32_t nextPc = pc + 4;
    uint32_t effAddr = static_cast<uint32_t>(static_cast<int32_t>(gpr[rs]) + simm);

    switch (opcode) {
        case 0x00: {
            switch (funct) {
                case 0x00:
                    if (rd != 0) gpr[rd] = gpr[rt] << sa;
                    break;
                case 0x02:
                    if (rd != 0) gpr[rd] = gpr[rt] >> sa;
                    break;
                case 0x03:
                    if (rd != 0) gpr[rd] = static_cast<uint32_t>(static_cast<int32_t>(gpr[rt]) >> sa);
                    break;
                case 0x04:
                    if (rd != 0) gpr[rd] = gpr[rt] << (gpr[rs] & 0x1Fu);
                    break;
                case 0x06:
                    if (rd != 0) gpr[rd] = gpr[rt] >> (gpr[rs] & 0x1Fu);
                    break;
                case 0x07:
                    if (rd != 0) gpr[rd] = static_cast<uint32_t>(static_cast<int32_t>(gpr[rt]) >> (gpr[rs] & 0x1Fu));
                    break;
                case 0x08:
                    nextPc = gpr[rs];
                    break;
                case 0x09:
                    if (rd != 0) gpr[rd] = nextPc + 4;
                    nextPc = gpr[rs];
                    break;
                case 0x10:
                    if (rd != 0) gpr[rd] = hi;
                    break;
                case 0x11:
                    hi = gpr[rs];
                    break;
                case 0x12:
                    if (rd != 0) gpr[rd] = lo;
                    break;
                case 0x13:
                    lo = gpr[rs];
                    break;
                case 0x18: {
                    int64_t prod = static_cast<int64_t>(static_cast<int32_t>(gpr[rs])) *
                                   static_cast<int64_t>(static_cast<int32_t>(gpr[rt]));
                    lo = static_cast<uint32_t>(prod & 0xFFFFFFFFULL);
                    hi = static_cast<uint32_t>((prod >> 32) & 0xFFFFFFFFULL);
                    break;
                }
                case 0x19: {
                    uint64_t prod = static_cast<uint64_t>(gpr[rs]) * static_cast<uint64_t>(gpr[rt]);
                    lo = static_cast<uint32_t>(prod & 0xFFFFFFFFULL);
                    hi = static_cast<uint32_t>((prod >> 32) & 0xFFFFFFFFULL);
                    break;
                }
                case 0x1A: {
                    int32_t a = static_cast<int32_t>(gpr[rs]);
                    int32_t b = static_cast<int32_t>(gpr[rt]);
                    if (b != 0) {
                        lo = static_cast<uint32_t>(a / b);
                        hi = static_cast<uint32_t>(a % b);
                    }
                    break;
                }
                case 0x1B: {
                    if (gpr[rt] != 0) {
                        lo = gpr[rs] / gpr[rt];
                        hi = gpr[rs] % gpr[rt];
                    }
                    break;
                }
                case 0x20:
                case 0x21:
                    if (rd != 0) gpr[rd] = gpr[rs] + gpr[rt];
                    break;
                case 0x22:
                case 0x23:
                    if (rd != 0) gpr[rd] = gpr[rs] - gpr[rt];
                    break;
                case 0x24:
                    if (rd != 0) gpr[rd] = gpr[rs] & gpr[rt];
                    break;
                case 0x25:
                    if (rd != 0) gpr[rd] = gpr[rs] | gpr[rt];
                    break;
                case 0x26:
                    if (rd != 0) gpr[rd] = gpr[rs] ^ gpr[rt];
                    break;
                case 0x27:
                    if (rd != 0) gpr[rd] = ~(gpr[rs] | gpr[rt]);
                    break;
                case 0x2A:
                    if (rd != 0) gpr[rd] = (static_cast<int32_t>(gpr[rs]) < static_cast<int32_t>(gpr[rt])) ? 1u : 0u;
                    break;
                default:
                    break;
            }
            break;
        }
        case 0x01: {
            int32_t v = static_cast<int32_t>(gpr[rs]);
            bool link = (rt == 0x10 || rt == 0x11);
            bool take = ((rt == 0x00 || rt == 0x10) && v < 0) ||
                        ((rt == 0x01 || rt == 0x11) && v >= 0);
            if (link) gpr[31] = nextPc + 4;
            if (take) {
                nextPc = static_cast<uint32_t>(static_cast<int32_t>(nextPc) + (simm << 2));
            }
            break;
        }
        case 0x02:
            nextPc = (nextPc & 0xF0000000u) | (target << 2);
            break;
        case 0x03:
            gpr[31] = nextPc + 4;
            nextPc = (nextPc & 0xF0000000u) | (target << 2);
            break;
        case 0x04:
            if (gpr[rs] == gpr[rt]) {
                nextPc = static_cast<uint32_t>(static_cast<int32_t>(nextPc) + (simm << 2));
            }
            break;
        case 0x05:
            if (gpr[rs] != gpr[rt]) {
                nextPc = static_cast<uint32_t>(static_cast<int32_t>(nextPc) + (simm << 2));
            }
            break;
        case 0x06:
            if (static_cast<int32_t>(gpr[rs]) <= 0) {
                nextPc = static_cast<uint32_t>(static_cast<int32_t>(nextPc) + (simm << 2));
            }
            break;
        case 0x07:
            if (static_cast<int32_t>(gpr[rs]) > 0) {
                nextPc = static_cast<uint32_t>(static_cast<int32_t>(nextPc) + (simm << 2));
            }
            break;
        case 0x08:
        case 0x09:
            if (rt != 0) gpr[rt] = static_cast<uint32_t>(static_cast<int32_t>(gpr[rs]) + simm);
            break;
        case 0x0A:
            if (rt != 0) gpr[rt] = (static_cast<int32_t>(gpr[rs]) < simm) ? 1u : 0u;
            break;
        case 0x0B:
            if (rt != 0) gpr[rt] = (gpr[rs] < static_cast<uint32_t>(simm)) ? 1u : 0u;
            break;
        case 0x0C:
            if (rt != 0) gpr[rt] = gpr[rs] & uimm;
            break;
        case 0x0D:
            if (rt != 0) gpr[rt] = gpr[rs] | uimm;
            break;
        case 0x0E:
            if (rt != 0) gpr[rt] = gpr[rs] ^ uimm;
            break;
        case 0x0F:
            if (rt != 0) gpr[rt] = uimm << 16;
            break;
        case 0x10: {
            if (rs == 0x00 && rt != 0) {
                gpr[rt] = cop0[rd];
            } else if (rs == 0x04) {
                cop0[rd] = gpr[rt];
            }
            break;
        }
        case 0x11: {
            if (rs == 0x00 && rt != 0) {
                gpr[rt] = fpr[rd];
            } else if (rs == 0x04) {
                fpr[rd] = gpr[rt];
            } else if (rs == 0x02 && rt != 0) {
                gpr[rt] = (rd == 31) ? fcr31 : 0u;
            } else if (rs == 0x06 && rd == 31) {
                fcr31 = gpr[rt];
            } else if (rs == 0x08) {
                bool cond = (rt == 0) ? !fpuCond : fpuCond;
                if (cond) {
                    nextPc = static_cast<uint32_t>(static_cast<int32_t>(nextPc) + (simm << 2));
                }
            } else if (rs == 0x10) {
                uint32_t fd = sa;
                uint32_t fs = rd;
                uint32_t ft = rt;
                float a = bitsToFloat(fpr[fs]);
                float b = bitsToFloat(fpr[ft]);
                switch (funct) {
                    case 0x00: fpr[fd] = floatToBits(a + b); break;
                    case 0x01: fpr[fd] = floatToBits(a - b); break;
                    case 0x02: fpr[fd] = floatToBits(a * b); break;
                    case 0x03: if (b != 0.0f) fpr[fd] = floatToBits(a / b); break;
                    case 0x04: if (a >= 0.0f) fpr[fd] = floatToBits(std::sqrt(a)); break;
                    case 0x05: fpr[fd] = floatToBits(std::fabs(a)); break;
                    case 0x06: fpr[fd] = fpr[fs]; break;
                    case 0x07: fpr[fd] = floatToBits(-a); break;
                    case 0x0C: fpr[fd] = static_cast<uint32_t>(static_cast<int32_t>(std::round(a))); break; // ROUND.W.S
                    case 0x0D: fpr[fd] = static_cast<uint32_t>(static_cast<int32_t>(std::trunc(a))); break; // TRUNC.W.S
                    case 0x0E: fpr[fd] = static_cast<uint32_t>(static_cast<int32_t>(std::ceil(a)));  break; // CEIL.W.S
                    case 0x0F: fpr[fd] = static_cast<uint32_t>(static_cast<int32_t>(std::floor(a))); break; // FLOOR.W.S
                    case 0x24: fpr[fd] = static_cast<uint32_t>(static_cast<int32_t>(a)); break;
                    case 0x32: fpuCond = (a == b); break;
                    case 0x3C: fpuCond = (a < b);  break;
                    case 0x3E: fpuCond = (a <= b); break;
                    default: break;
                }
            } else if (rs == 0x14) {
                uint32_t fd = sa;
                uint32_t fs = rd;
                if (funct == 0x20) {
                    int32_t iv = static_cast<int32_t>(fpr[fs]);
                    fpr[fd] = floatToBits(static_cast<float>(iv));
                }
            }
            break;
        }
        case 0x14:
            if (gpr[rs] == gpr[rt]) {
                nextPc = static_cast<uint32_t>(static_cast<int32_t>(nextPc) + (simm << 2));
            }
            break;
        case 0x15:
            if (gpr[rs] != gpr[rt]) {
                nextPc = static_cast<uint32_t>(static_cast<int32_t>(nextPc) + (simm << 2));
            }
            break;
        case 0x20:
            if (rt != 0) gpr[rt] = static_cast<uint32_t>(static_cast<int8_t>(read8(effAddr)));
            break;
        case 0x21:
            if (rt != 0) gpr[rt] = static_cast<uint32_t>(static_cast<int16_t>(read16(effAddr)));
            break;
        case 0x22: {
            if (rt != 0) {
                uint32_t shift = (effAddr & 3u) * 8u;
                uint32_t word = read32(effAddr & ~3u);
                uint32_t mask = 0xFFFFFFFFu << shift;
                gpr[rt] = (gpr[rt] & ~mask) | ((word << shift) & mask);
            }
            break;
        }
        case 0x23:
            if (rt != 0) gpr[rt] = read32(effAddr);
            break;
        case 0x24:
            if (rt != 0) gpr[rt] = static_cast<uint32_t>(read8(effAddr));
            break;
        case 0x25:
            if (rt != 0) gpr[rt] = static_cast<uint32_t>(read16(effAddr));
            break;
        case 0x26: {
            if (rt != 0) {
                uint32_t shift = (3u - (effAddr & 3u)) * 8u;
                uint32_t word = read32(effAddr & ~3u);
                uint32_t mask = 0xFFFFFFFFu >> shift;
                gpr[rt] = (gpr[rt] & ~mask) | ((word >> shift) & mask);
            }
            break;
        }
        case 0x27:
            if (rt != 0) gpr[rt] = read32(effAddr);
            break;
        case 0x28:
            write8(effAddr, static_cast<uint8_t>(gpr[rt] & 0xFFu));
            break;
        case 0x29:
            write16(effAddr, static_cast<uint16_t>(gpr[rt] & 0xFFFFu));
            break;
        case 0x2A: {
            uint32_t shift = (effAddr & 3u) * 8u;
            uint32_t aligned = effAddr & ~3u;
            uint32_t word = read32(aligned);
            uint32_t mask = 0xFFFFFFFFu >> shift;
            write32(aligned, (word & ~mask) | ((gpr[rt] >> shift) & mask));
            break;
        }
        case 0x2B:
            write32(effAddr, gpr[rt]);
            break;
        case 0x2E: {
            uint32_t shift = (3u - (effAddr & 3u)) * 8u;
            uint32_t aligned = effAddr & ~3u;
            uint32_t word = read32(aligned);
            uint32_t mask = 0xFFFFFFFFu << shift;
            write32(aligned, (word & ~mask) | ((gpr[rt] << shift) & mask));
            break;
        }
        case 0x31:
            fpr[rt] = read32(effAddr);
            break;
        case 0x39:
            write32(effAddr, fpr[rt]);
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
    intcStat ^= 0x1u;
    vuKickCount++;
    clearGsFramebuffer((intcStat & 1u) ? 0xFF182438u : 0xFF101820u);

    int boxX = static_cast<int>((frameCount * 4) % (GS_W - 40));
    uint32_t boxColor = (padMask != 0) ? 0xFF22CC66u : 0xFF3388EEu;
    drawGsRect(boxX, 90, 40, 40, boxColor);

    for (int i = 0; i < 128; ++i) {
        stepInstruction();
    }

    std::ostringstream out;
    out << "Frame: " << frameCount
        << " | Inst: " << instCount
        << " | GIF: " << gifPacketCount
        << " | Px: " << gsDrawnPixels
        << " | PC: 0x" << std::hex << pc << std::dec
        << " | VK: " << (vulkanReady ? "OK" : "OFF")
        << " | Scale: " << settings.internalScale << "x"
        << " | FPS: " << settings.fpsCap
        << " | Pad: " << padMask;
    return out.str();
}

std::string Ps2Core::getStatus() const {
    std::ostringstream out;
    out << "BIOS: " << (biosLoaded ? "Yuklu" : "Yok")
        << " | Oyun: " << loadedRomName
        << " | ELF: " << (elfDetected ? "Var" : "Yok");
    if (elfDetected) {
        out << " (0x" << std::hex << elfEntry << std::dec << ")";
    }
    out << " | " << bootExecutable
        << " | VK: " << (vulkanReady ? "Hazir" : "Hazir Degil");
    return out.str();
}
