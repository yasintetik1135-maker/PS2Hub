#pragma once
#include <cstdint>
#include <string>
#include <vector>

struct Ps2Settings {
    int internalScale = 2;      // 1x, 2x, 3x
    int fpsCap = 60;            // 30, 60, 120
    bool vulkanEnabled = true;  // Xclipse 940 / Vulkan flag
    bool frameGenEnabled = false;
};

class Ps2Core {
public:
    Ps2Core();
    bool loadBios(const std::string& path);
    bool loadGameImage(const std::string& path);
    void setSettings(const Ps2Settings& s);
    void setVirtualInput(uint32_t buttonMask, float lx, float ly);
    std::string stepFrame();
    std::string getStatus() const;

private:
    uint32_t read32(uint32_t addr) const;
    void write32(uint32_t addr, uint32_t val);
    void stepInstruction();
    std::string parseSystemCnfFromIso(const std::string& path) const;

    std::vector<uint8_t> eeRam;     // 32 MB Emotion Engine RAM
    std::vector<uint8_t> biosRom;   // BIOS image
    uint32_t gpr[32]{};             // MIPS R5900 general purpose registers
    uint32_t hi = 0;
    uint32_t lo = 0;
    uint32_t pc = 0xBFC00000;       // MIPS reset vector
    uint64_t frameCount = 0;
    uint64_t instCount = 0;
    uint32_t padMask = 0;
    Ps2Settings settings;
    std::string loadedRomName = "Yok";
    std::string bootExecutable = "Bilinmiyor";
    bool biosLoaded = false;
};
    bool initVulkan(void* nativeWindowPtr);
    bool isVulkanReady() const;
private:
    bool vulkanReady = false;
