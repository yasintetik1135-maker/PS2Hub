#pragma once
#include <cstdint>
#include <string>
#include <vector>

struct Ps2Settings {
    int internalScale = 2;
    int fpsCap = 60;
    bool vulkanEnabled = true;
    bool frameGenEnabled = false;
};

class Ps2Core {
public:
    Ps2Core();
    bool loadBios(const std::string& path);
    bool loadGameImage(const std::string& path);
    void setSettings(const Ps2Settings& s);
    void setVirtualInput(uint32_t buttonMask, float lx, float ly);
    bool initVulkan(void* nativeWindowPtr);
    bool isVulkanReady() const;
    bool presentFramebuffer(void* nativeWindowPtr);
    std::string stepFrame();
    std::string getStatus() const;

private:
    uint8_t read8(uint32_t addr) const;
    uint16_t read16(uint32_t addr) const;
    uint32_t read32(uint32_t addr) const;
    void write8(uint32_t addr, uint8_t val);
    void write16(uint32_t addr, uint16_t val);
    void write32(uint32_t addr, uint32_t val);
    void stepInstruction();
    void clearGsFramebuffer(uint32_t rgba);
    void drawGsRect(int x0, int y0, int w, int h, uint32_t rgba);
    void drawGsHLine(int x0, int x1, int y, uint32_t rgba);
    void processGifPacket(uint32_t gifTagLo, uint32_t gifTagHi);
    void kickDmaChannel(uint32_t channel, uint32_t qwc);
    std::string parseSystemCnfFromIso(const std::string& path) const;
    bool scanAndLoadElfInBuffer(const std::string& buf, uint32_t& outEntry, uint32_t& outLoadedSegs);

    static constexpr int GS_W = 320;
    static constexpr int GS_H = 240;

    std::vector<uint8_t> eeRam;
    std::vector<uint8_t> iopRam;
    std::vector<uint8_t> biosRom;
    std::vector<uint32_t> gsFb;
    uint32_t gpr[32]{};
    uint32_t cop0[32]{};
    uint32_t fpr[32]{};
    uint32_t fcr31 = 0;
    bool fpuCond = false;
    uint32_t hi = 0;
    uint32_t lo = 0;
    uint32_t pc = 0xBFC00000;
    uint32_t intcStat = 0;
    uint32_t dmacStat = 0;
    uint64_t frameCount = 0;
    uint64_t instCount = 0;
    uint64_t gifPacketCount = 0;
    uint64_t gifTagCount = 0;
    uint64_t vuKickCount = 0;
    uint64_t dmaTransferCount = 0;
    uint64_t spuSampleCount = 0;
    uint64_t gsDrawnPixels = 0;
    uint32_t padMask = 0;
    Ps2Settings settings;
    std::string loadedRomName = "Yok";
    std::string bootExecutable = "Bilinmiyor";
    bool biosLoaded = false;
    bool vulkanReady = false;
    bool elfDetected = false;
    uint32_t elfEntry = 0;
    uint32_t elfLoadedSegments = 0;
};
