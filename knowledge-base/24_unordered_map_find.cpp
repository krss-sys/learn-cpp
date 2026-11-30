#include <cstdint>
#include <iostream>
#include <mutex>
#include <string>
#include <unordered_map>

class OffsetTracker {
   public:
    uint64_t get(const std::string& topic, const std::string& group) const {
        std::lock_guard<std::mutex> lock(mtx_);
        auto it = offsets_.find(topic + "/" + group);
        if (it == offsets_.end()) return 0;
        return it->second;
    }

    bool commit(const std::string& topic, const std::string& group, uint64_t offset) {
        std::lock_guard<std::mutex> lock(mtx_);
        auto key = topic + "/" + group;
        auto it = offsets_.find(key);
        if (it != offsets_.end()) {
            if (offset < it->second) return false;
            it->second = offset;
        } else {
            offsets_[key] = offset;
        }
        return true;
    }

   private:
    mutable std::mutex mtx_;
    std::unordered_map<std::string, uint64_t> offsets_;
};

int main() {
    OffsetTracker tracker;

    std::cout << "get ban dau: " << tracker.get("orders", "analytics") << "\n";

    bool ok1 = tracker.commit("orders", "analytics", 10);
    std::cout << "commit 10: " << ok1 << "\n";
    std::cout << "get sau commit: " << tracker.get("orders", "analytics") << "\n";

    bool ok2 = tracker.commit("orders", "analytics", 5);
    std::cout << "commit 5 (lùi): " << ok2 << "\n";
    std::cout << "get vẫn: " << tracker.get("orders", "analytics") << "\n";

    bool ok3 = tracker.commit("orders", "analytics", 20);
    std::cout << "commit 20: " << ok3 << "\n";
    std::cout << "get cuối: " << tracker.get("orders", "analytics") << "\n";

    tracker.commit("orders", "billing", 7);
    std::cout << "analytics: " << tracker.get("orders", "analytics") << "\n";
    std::cout << "billing: " << tracker.get("orders", "billing") << "\n";
}