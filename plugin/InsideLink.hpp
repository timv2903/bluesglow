// Bluesglow – how the window reaches the running amp of its plugin
//
// The page "Inside the Amp" shows far more values than one could send as parameters. In all formats plugin and
// window are one file and run in the same process, so the plugin enters the place where its amp leaves the values
// (AmpProbe.hpp) in a list, and tells the window the number of the entry, as a hidden meter. The entry is shared: it
// lives as long as one of the two needs it. A host that runs plugin and window in two processes gets no picture, and
// the page says so.
// The list lives as long as the last plugin needs it: when a host ends without closing the plugin file, the copy that the
// framework keeps to describe the plugin goes after everything static in here.
#pragma once

#include "circuit/AmpProbe.hpp"

#include <cstdint>
#include <map>
#include <memory>
#include <mutex>
#include <random>

namespace bf {

class InsideLink {
public:
    // a new entry, on the side of the plugin
    InsideLink() : list_(list()), probe_(std::make_shared<ckt::AmpProbe>())
    {
        const std::lock_guard<std::mutex> lock(list_->mutex);
        // by chance: the number of a plugin in another process does not fit one in this
        std::random_device dice;
        do number_ = static_cast<int>(1 + dice() % 65535u);
        while (list_->entries.count(number_) != 0);
        list_->entries[number_] = probe_;
    }
    ~InsideLink()
    {
        const std::lock_guard<std::mutex> lock(list_->mutex);
        list_->entries.erase(number_);
    }
    InsideLink(const InsideLink&) = delete;
    InsideLink& operator=(const InsideLink&) = delete;

    int number() const noexcept { return number_; }
    ckt::AmpProbe* probe() const noexcept { return probe_.get(); }

    // the side of the window; nullptr: no such plugin here
    static std::shared_ptr<ckt::AmpProbe> find(int number)
    {
        const std::shared_ptr<List> l = list();
        const std::lock_guard<std::mutex> lock(l->mutex);
        const auto it = l->entries.find(number);
        return it != l->entries.end() ? it->second : nullptr;
    }

private:
    struct List {
        std::mutex mutex;
        std::map<int, std::shared_ptr<ckt::AmpProbe>> entries;
    };
    static std::shared_ptr<List> list()
    {
        static const std::shared_ptr<List> l = std::make_shared<List>();
        return l;
    }

    const std::shared_ptr<List> list_;
    std::shared_ptr<ckt::AmpProbe> probe_;
    int number_ = 0;
};

} // namespace bf
