#include "../src/maze.hpp"
#include <cassert>
#include <sstream>

int main() {
    maze::RingQueue q(2);
    q.push(9); q.push(7);
    assert(q.pop() == 9);
    q.push(6);
    assert(q.pop() == 7 && q.pop() == 6 && q.empty());
    bool underflow = false;
    try { q.pop(); } catch (const std::logic_error&) { underflow = true; }
    assert(underflow);

    maze::Shards shards(4);
    shards.insert(0); shards.insert(2); shards.insert(3); shards.insert(2);
    assert(shards.size() == 3);
    assert(shards.erase(2) && !shards.erase(2));
    std::string pixels(4,' ');
    shards.draw(pixels);
    assert(pixels == ".  .");
    assert(shards.erase(3) && shards.erase(0) && shards.size() == 0);

    std::istringstream input("#######\n#@...X#\n#######\n");
    auto level = maze::Level::read(input);
    auto distance = level.distances(level.player);
    assert(distance[level.sentinels.front()] == 4);
    maze::Game game(level);
    game.step(3); game.step(3); game.step(3);
    assert(game.complete() && game.score == 130 && game.xp == 30);
    game.step(3);
    assert(game.score == 130 && game.turns() == 3);
    maze::Game caught(level,0,50);
    for (int i=0; i<8; ++i) caught.step(-1);
    assert(caught.lives == 3);
    for (int i=0; i<8; ++i) caught.step(-1);
    assert(caught.lives == 2);

    auto tree=maze::skill_tree();
    auto [nodes,depth,leaves]=maze::statistics(tree.get());
    assert(nodes==5 && depth==3 && leaves==2);
}
