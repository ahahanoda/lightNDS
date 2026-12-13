// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef EMU_CORE_H
#define EMU_CORE_H
#include <stddef.h>
#include <stdint.h>
#include <sys/mman.h>

// コアの大きな確保はすべてここを通し、上限を超えたら失敗させる
class MemoryArena {
public:
    explicit MemoryArena(size_t cap) : cap_(cap), used_(0), count_(0) {}
    ~MemoryArena() { while (count_) { --count_; munmap(ptr_[count_], len_[count_]); } }
    void* alloc(size_t n, bool exec = false) {
        n = (n + 4095) & ~(size_t)4095;
        if (!n || count_ == 32 || n > cap_ - used_) return 0;
        int prot = PROT_READ | PROT_WRITE | (exec ? PROT_EXEC : 0);
        void* p = mmap(0, n, prot, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
        if (p == MAP_FAILED) return 0;
        ptr_[count_] = p; len_[count_++] = n; used_ += n;
        return p;
    }
    size_t used() const { return used_; }
private:
    size_t cap_, used_, len_[32];
    void* ptr_[32];
    int count_;
};

struct CoreConfig { bool antialias3D; bool simple3D; size_t jitCacheBytes; };
enum { SCREEN_W = 256, SCREEN_H = 192 };
// キービット: A,B,SELECT,START,RIGHT,LEFT,UP,DOWN,R,L,X,Y (bit0..11)

class EmuCore {
public:
    virtual ~EmuCore() {}
    virtual bool init(MemoryArena& mem, const CoreConfig& cfg) = 0;
    // ROMは全体をRAMに読まず、必要な部分だけ読むこと
    virtual bool loadRom(const char* path) = 0;
    virtual void runFrame(bool render) = 0;
    virtual const uint16_t* getFramebuffer(int screen) const = 0; // 0=上, 1=下 (RGB565)
    virtual void setInput(uint32_t keys, bool touching, int x, int y) = 0;
};
EmuCore* createCore(); // 本物のコアに差し替えるときは stub_core.cpp を削除
#endif
