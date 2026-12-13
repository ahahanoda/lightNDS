// SPDX-License-Identifier: GPL-3.0-or-later
// 動作確認用スタブ。DSのエミュレーションは行わない。
#include "emu_core.h"
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>

class StubCore : public EmuCore {
    uint16_t* fb_[2];
    uint32_t keys_, frame_, seed_;
    bool touch_;
    int tx_, ty_, fd_;
    void rect(int s, int x, int y, int w, int h, uint16_t c) {
        for (int j = y < 0 ? 0 : y; j < y + h && j < SCREEN_H; ++j)
            for (int i = x < 0 ? 0 : x; i < x + w && i < SCREEN_W; ++i)
                fb_[s][j * SCREEN_W + i] = c;
    }
public:
    StubCore() : keys_(0), frame_(0), seed_(0), touch_(false), tx_(0), ty_(0), fd_(-1) {}
    ~StubCore() { if (fd_ >= 0) close(fd_); }
    bool init(MemoryArena& mem, const CoreConfig&) {
        for (int i = 0; i < 2; ++i) {
            fb_[i] = (uint16_t*)mem.alloc(SCREEN_W * SCREEN_H * 2);
            if (!fb_[i]) return false;
        }
        return true;
    }
    bool loadRom(const char* path) {
        fd_ = open(path, O_RDONLY);
        uint8_t h[0x200];
        struct stat st;
        if (fd_ < 0 || fstat(fd_, &st) || read(fd_, h, sizeof h) != (ssize_t)sizeof h) return false;
        uint32_t arm9 = h[0x20] | (h[0x21] << 8) | (h[0x22] << 16) | ((uint32_t)h[0x23] << 24);
        if (arm9 < 0x200 || (off_t)arm9 >= st.st_size) return false;
        for (int i = 0; i < 16; ++i) seed_ = seed_ * 31 + h[i];
        return true;
    }
    void runFrame(bool render) {
        ++frame_;
        if (!render) return;
        for (int y = 0; y < SCREEN_H; ++y)
            for (int x = 0; x < SCREEN_W; ++x)
                fb_[0][y * SCREEN_W + x] = (uint16_t)(((x + frame_) >> 3) + ((y >> 2) << 5) + seed_);
        rect(1, 0, 0, SCREEN_W, SCREEN_H, 0x1082);
        for (int b = 0; b < 12; ++b)
            rect(1, 8 + b * 20, 8, 16, 16, (keys_ >> b) & 1 ? 0x07E0 : 0x4208);
        if (touch_) { rect(1, tx_ - 8, ty_, 17, 1, 0xFFFF); rect(1, tx_, ty_ - 8, 1, 17, 0xFFFF); }
    }
    const uint16_t* getFramebuffer(int s) const { return fb_[s]; }
    void setInput(uint32_t k, bool t, int x, int y) { keys_ = k; touch_ = t; tx_ = x; ty_ = y; }
};
EmuCore* createCore() { return new StubCore(); }
