// Bluesglow – undo and redo
//
// A step is what one action changed: turning a knob, choosing a preset, loading an impulse response. It
// holds only the parameters of that action, so going back leaves alone what the automation of the host
// did in the meantime.
#pragma once

#include <string>
#include <utility>
#include <vector>

namespace bf {

struct HistoryStep {
    struct Change { int param; float before, after; };
    // what else belongs to a sound: the preset that is shown and the file of the user cabinet
    struct Around {
        std::string preset, irFile;
        bool operator==(const Around& o) const { return preset == o.preset && irFile == o.irFile; }
    };
    std::string name;                // of the action, for the message
    std::vector<Change> changes;     // in the order in which they were made
    Around before, after;
};

class History {
public:
    static constexpr size_t kMost = 200;

    // one action begins; everything up to close() is one step
    void open(std::string name, HistoryStep::Around now)
    {
        if (open_) return;
        open_ = true;
        step_ = HistoryStep();
        step_.name = std::move(name);
        step_.before = std::move(now);
    }
    bool isOpen() const noexcept { return open_; }
    void change(int param, float before, float after)
    {
        if (!open_) return;
        for (HistoryStep::Change& c : step_.changes)
            if (c.param == param) { c.after = after; return; }
        step_.changes.push_back({ param, before, after });
    }
    // false if nothing has changed in the end
    bool close(HistoryStep::Around now)
    {
        if (!open_) return false;
        open_ = false;
        step_.after = std::move(now);
        std::vector<HistoryStep::Change> real;
        for (const HistoryStep::Change& c : step_.changes)
            if (c.before != c.after) real.push_back(c);
        step_.changes.swap(real);
        if (step_.changes.empty() && step_.before == step_.after) return false;
        steps_.resize(at_);   // what was undone before is gone now
        steps_.push_back(std::move(step_));
        if (steps_.size() > kMost) steps_.erase(steps_.begin());
        at_ = steps_.size();
        return true;
    }

    // the open step counts as well: undo() of the session closes it first
    bool canUndo() const noexcept { return at_ > 0 || openWithChanges(); }
    bool canRedo() const noexcept { return at_ < steps_.size() && !openWithChanges(); }
    // the step to take back (its `before`) or to make again (its `after`)
    const HistoryStep& undo() { return steps_[--at_]; }
    const HistoryStep& redo() { return steps_[at_++]; }

    void clear()
    {
        steps_.clear();
        at_ = 0;
        open_ = false;
    }

private:
    bool openWithChanges() const noexcept
    {
        if (open_)
            for (const HistoryStep::Change& c : step_.changes)
                if (c.before != c.after) return true;
        return false;
    }

    std::vector<HistoryStep> steps_;
    size_t at_ = 0;   // number of steps that are done and not taken back
    HistoryStep step_;
    bool open_ = false;
};

} // namespace bf
