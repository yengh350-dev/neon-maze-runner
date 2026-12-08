#pragma once
#include <algorithm>
#include <array>
#include <cstddef>
#include <fstream>
#include <iostream>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

namespace maze {
using std::string;
constexpr int no_cell = -1;

class RingQueue {
    std::vector<int> buffer_;
    std::size_t head_ = 0, size_ = 0;
public:
    explicit RingQueue(std::size_t capacity) : buffer_(capacity) {
        if (!capacity) throw std::invalid_argument("Queue capacity must be positive");
    }
    bool empty() const { return size_ == 0; }
    void push(int value) {
        if (size_ == buffer_.size()) throw std::logic_error("BFS queue overflow");
        buffer_[(head_ + size_) % buffer_.size()] = value;
        ++size_;
    }
    int pop() {
        if (empty()) throw std::logic_error("BFS queue underflow");
        int result = buffer_[head_];
        head_ = (head_ + 1) % buffer_.size();
        --size_;
        return result;
    }
};

class Shards {
    struct Node { int next = no_cell, previous = no_cell; bool present = false; };
    std::vector<Node> nodes_;
    int head_ = no_cell;
    int count_ = 0;
public:
    explicit Shards(std::size_t cells) : nodes_(cells) {}
    void insert(int id) {
        auto& node = nodes_.at(id);
        if (node.present) return;
        node = {head_, no_cell, true};
        if (head_ != no_cell) nodes_[head_].previous = id;
        head_ = id;
        ++count_;
    }
    bool erase(int id) {
        auto& node = nodes_.at(id);
        if (!node.present) return false;
        if (node.previous == no_cell) head_ = node.next;
        else nodes_[node.previous].next = node.next;
        if (node.next != no_cell) nodes_[node.next].previous = node.previous;
        node = {};
        --count_;
        return true;
    }
    int size() const { return count_; }
    void draw(string& pixels) const {
        for (int p = head_; p != no_cell; p = nodes_[p].next) pixels[p] = '.';
    }
};

struct Level {
    int width = 0, height = 0, player = no_cell;
    string terrain;
    std::vector<int> sentinels, shards;
    std::vector<std::array<int,4>> edges;

    std::vector<int> distances(int target) const {
        std::vector<int> result(edges.size(), no_cell);
        RingQueue pending(edges.size());
        result.at(target) = 0;
        pending.push(target);
        while (!pending.empty()) {
            int source = pending.pop();
            for (int neighbor : edges[source]) {
                if (neighbor == no_cell || result[neighbor] != no_cell) continue;
                result[neighbor] = result[source] + 1;
                pending.push(neighbor);
            }
        }
        return result;
    }

    static Level read(std::istream& in) {
        Level level;
        string row;
        while (std::getline(in,row)) {
            if (!row.empty() && row.back() == '\r') row.pop_back();
            if (level.height == 0) level.width = static_cast<int>(row.size());
            if (level.width < 3 || level.width > 80 || row.size() != static_cast<unsigned>(level.width) ||
                level.height >= 60) throw std::runtime_error("Level must be rectangular, 3–80 columns and at most 60 rows.");
            for (char cell : row) {
                int id = static_cast<int>(level.terrain.size());
                if (cell == '@') {
                    if (level.player != no_cell) throw std::runtime_error("Duplicate runner spawn.");
                    level.player = id;
                } else if (cell == 'X') level.sentinels.push_back(id);
                else if (cell == '.') level.shards.push_back(id);
                else if (cell != '#' && cell != ' ') throw std::runtime_error("Unknown level tile.");
                level.terrain += cell == '#' ? '#' : ' ';
            }
            ++level.height;
        }
        if (in.bad() || level.height < 3 || level.player == no_cell || level.sentinels.empty() ||
            level.sentinels.size() > 8 || level.shards.empty())
            throw std::runtime_error("Level needs one runner, 1–8 sentinels and at least one shard.");
        level.edges.resize(level.terrain.size(), {no_cell,no_cell,no_cell,no_cell});
        const std::array<int,4> dx{0,-1,0,1}, dy{-1,0,1,0};
        for (int y = 0; y < level.height; ++y) {
            for (int x = 0; x < level.width; ++x) {
                int source = y * level.width + x;
                if (level.terrain[source] == '#') continue;
                for (int d = 0; d < 4; ++d) {
                    int nx = x + dx[d], ny = y + dy[d], next = ny * level.width + nx;
                    if (nx >= 0 && nx < level.width && ny >= 0 && ny < level.height && level.terrain[next] != '#')
                        level.edges[source][d] = next;
                }
            }
        }
        auto reachable = level.distances(level.player);
        for (int id : level.shards)
            if (reachable[id] < 0) throw std::runtime_error("Unreachable shard.");
        for (int id : level.sentinels)
            if (reachable[id] < 0) throw std::runtime_error("Unreachable sentinel spawn.");
        return level;
    }
};

struct Skill {
    string name, effect;
    int threshold;
    std::unique_ptr<Skill> left, right;
};

inline std::unique_ptr<Skill> skill_tree() {
    auto leaf = [](string name, string effect, int threshold) {
        return std::make_unique<Skill>(Skill{std::move(name), std::move(effect),threshold,nullptr,nullptr});
    };
    auto root = leaf("Runner core", "Collect energy shards", 0);
    root->left = leaf("Shield", "Absorb one collision per level", 40);
    root->right = leaf("Echo", "Show distance to nearest sentinel", 30);
    root->left->left = leaf("Overcharge", "Level clear grants 100 bonus points", 130);
    root->right->right = leaf("Stasis", "Sentinels move every third turn", 80);
    return root;
}

struct SkillStats { int nodes, depth, leaves; };

inline SkillStats statistics(const Skill* root) {
    if (!root) return {0,0,0};
    auto left = statistics(root->left.get()), right = statistics(root->right.get());
    return {1+left.nodes+right.nodes,1+std::max(left.depth,right.depth),
        !root->left && !root->right ? 1 : left.leaves+right.leaves};
}

inline void print_skills(const Skill* root, int earned, bool active = true, int indent = 0) {
    if (!root) return;
    active = active && earned >= root->threshold;
    std::cout << string(indent,' ') << (active ? "[ON] " : "[--] ") << root->name
              << " @" << root->threshold << " XP  " << root->effect << '\n';
    print_skills(root->left.get(),earned,active,indent+2);
    print_skills(root->right.get(),earned,active,indent+2);
}

class Game {
    const Level& level_;
    Shards shards_;
    int runner_;
    std::vector<int> sentinels_;
    int turns_ = 0;
    bool shield_used_ = false;
public:
    int score, xp, lives;
    Game(const Level& level, int points = 0, int energy = 0, int health = 3)
        : level_(level), shards_(level.edges.size()), runner_(level.player), sentinels_(level.sentinels),
          score(points), xp(energy), lives(health) {
        for (int id : level.shards) shards_.insert(id);
    }
    int remaining() const { return shards_.size(); }
    int turns() const { return turns_; }
    bool complete() const { return remaining() == 0; }
    bool terminal() const { return complete() || lives == 0; }

    void collision() {
        if (xp >= 40 && !shield_used_) shield_used_ = true;
        else --lives;
        runner_ = level_.player;
        sentinels_ = level_.sentinels;
    }

    void step(int direction) {
        if (terminal()) return;
        ++turns_;
        if (direction >= 0 && level_.edges[runner_].at(direction) != no_cell)
            runner_ = level_.edges[runner_][direction];
        if (shards_.erase(runner_)) { score += 10; xp += 10; }
        auto hit = [&] { return std::find(sentinels_.begin(),sentinels_.end(),runner_) != sentinels_.end(); };
        if (hit()) collision();
        else if (!complete() && turns_ % (xp >= 80 ? 3 : 2) == 0) {
            auto distance = level_.distances(runner_);
            for (auto& sentinel : sentinels_) {
                for (int next : level_.edges[sentinel]) {
                    if (next != no_cell && distance[next] >= 0 && distance[next] == distance[sentinel]-1) {
                        sentinel = next;
                        break;
                    }
                }
            }
            if (hit()) collision();
        }
        if (complete() && lives > 0) score += xp >= 130 ? 200 : 100;
    }

    void display(std::size_t stage) const {
        string board = level_.terrain;
        shards_.draw(board);
        for (int sentinel : sentinels_) board[sentinel] = 'X';
        board[runner_] = '@';
        std::cout << "\nNEON MAZE RUNNER  /  SECTOR " << stage << '\n';
        for (int y = 0; y < level_.height; ++y) std::cout << board.substr(y*level_.width,level_.width) << '\n';
        std::cout << "Score " << score << "  XP " << xp << "  Lives " << lives << "  Shards " << remaining()
                  << "  Turns " << turns_;
        if (xp >= 40) std::cout << "  Shield " << (shield_used_ ? "spent" : "ready");
        if (xp >= 30) {
            auto distance = level_.distances(runner_);
            int nearest = std::numeric_limits<int>::max();
            for (int p : sentinels_) nearest = std::min(nearest,distance[p]);
            std::cout << "  Echo " << nearest;
        }
        std::cout << '\n';
    }
};
}
