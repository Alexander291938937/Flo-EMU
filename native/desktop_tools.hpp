#pragma once
#include "machine.hpp"

#include <deque>
#include <memory>
#include <string_view>

namespace flo {
// Snapshots contain volatile machine state only. The caller must clear them
// before replacing/resetting media, loading states or mutating from the debugger.
class RewindHistory {
    struct Snapshot;
    std::deque<std::unique_ptr<Snapshot>> snapshots;
public:
    RewindHistory();
    ~RewindHistory();
    void capture(Machine&);
    bool back(Machine&, unsigned frames);
    void clear();
};

class KeyPaste {
    struct Key { int row, column; bool shift; };
    std::deque<Key> pending;
public:
    // Throws without modifying the queue if any character cannot be represented.
    void enqueue(Model, std::wstring_view);
    // Apply just before a frame. Restore the host key snapshot afterwards.
    bool advance(Bus&);
    void clear() { pending.clear(); }
};
bool testDesktopTools();
}
