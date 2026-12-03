#include <iostream>
#include <memory>
#include <string>
#include <vector>

struct TopicLog {
    std::string name;
    explicit TopicLog(std::string n) : name(std::move(n)) {}
    void append(int x) { std::cout << name << " append " << x << "\n"; }
    ~TopicLog() { std::cout << name << " bi huy (tu delete)\n"; }
};

int main() {
    {
        auto log = std::make_unique<TopicLog>("orders");
        log->append(1);
        (*log).append(2);
        std::cout << "size ok\n";
    }

    {
        auto p = std::make_unique<TopicLog>("clicks");
        auto q = std::move(p);
        if (!p) std::cout << "p rong sau move\n";
        q->append(3);
    }

    {
        std::vector<std::unique_ptr<TopicLog>> logs;
        logs.push_back(std::make_unique<TopicLog>("a"));
        logs.push_back(std::make_unique<TopicLog>("b"));
        logs[0]->append(10);
        logs[1]->append(20);
    }

    {
        auto p = std::make_unique<TopicLog>("temp");
        p.reset();
        if (!p) std::cout << "p rong sau reset\n";
    }

    return 0;
}