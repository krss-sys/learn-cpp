#include <iostream>
#include <memory>
#include <string>
#include <vector>

struct TopicLog {
    std::string name;
    explicit TopicLog(std::string n) : name(std::move(n)) {};
    void append(int x) { std::cout << name << " append " << x << "\n"; }
    ~TopicLog() { std::cout << name << " bi huy (ref count ve 0)\n"; }
};

int main() {
    {
        auto p = std::make_shared<TopicLog>("orders");
        std::cout << "ref: " << p.use_count() << "\n";

        {
            auto q = p;
            std::cout << "ref sau copy: " << p.use_count() << "\n";
            q->append(1);
        }

        std::cout << "ref sau q huy: " << p.use_count() << "\n";
        p->append(2);
    }

    {
        auto p = std::make_shared<TopicLog>("clicks");
        auto q = std::move(p);
        if (!p) std::cout << "p rong sau move\n";
        std::cout << "q ref: " << q.use_count() << "\n";
        q->append(3);
    }

    {
        std::vector<std::shared_ptr<TopicLog>> logs;
        auto a = std::make_shared<TopicLog>("a");
        logs.push_back(a);
        logs.push_back(a);
        std::cout << "a ref: " << a.use_count() << "\n";
        logs[0]->append(10);
        logs[1]->append(20);
    }
    return 0;
}