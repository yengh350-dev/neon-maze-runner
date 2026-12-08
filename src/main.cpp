#include "maze.hpp"
#include <cstdio>
#include <cstdlib>
#include <fcntl.h>
#include <sys/file.h>
#include <cctype>
#include <unistd.h>
#include <filesystem>
#include <iomanip>
#include <optional>
#include <sstream>

using namespace maze;
namespace fs = std::filesystem;

struct Score { string player; int score, sectors, turns; };

bool before(const Score& a, const Score& b) {
    if (a.score != b.score) return a.score > b.score;
    if (a.sectors != b.sectors) return a.sectors > b.sectors;
    return a.turns < b.turns;
}

bool player_name(const string& name) {
    return !name.empty() && name.size() <= 32 &&
        std::all_of(name.begin(),name.end(),[](unsigned char c){ return c >= 32 && c != 127; });
}

std::vector<Score> load_scores(const fs::path& path) {
    if (!fs::exists(path)) return {};
    std::ifstream input(path);
    if (!input) throw std::runtime_error("Cannot load leaderboard.");
    std::vector<Score> scores;
    string line;
    while (std::getline(input,line)) {
        std::istringstream in(line);
        Score s;
        string extra;
        if (!(in >> std::quoted(s.player) >> s.score >> s.sectors >> s.turns) ||
            !player_name(s.player) || s.score < 0 || s.sectors < 0 || s.turns <= 0 || in >> extra)
            throw std::runtime_error("Invalid leaderboard row.");
        scores.push_back(std::move(s));
        if (scores.size() > 200) throw std::runtime_error("Leaderboard exceeds 200 rows.");
    }
    if (input.bad()) throw std::runtime_error("Cannot load leaderboard.");
    return scores;
}

void sort_scores(std::vector<Score>& scores) {
    for (std::size_t i=1; i<scores.size(); ++i) {
        auto entry = std::move(scores[i]);
        std::size_t j=i;
        while (j>0 && before(entry,scores[j-1])) {
            scores[j] = std::move(scores[j-1]);
            --j;
        }
        scores[j] = std::move(entry);
    }
}

class ScoreLock {
    int fd_;
public:
    explicit ScoreLock(const fs::path& path) : fd_(open(path.c_str(), O_RDWR | O_CREAT | O_NOFOLLOW, 0600)) {
        if (fd_ < 0) throw std::runtime_error("Cannot open leaderboard lock.");
        if (flock(fd_,LOCK_EX | LOCK_NB) != 0) {
            close(fd_);
            throw std::runtime_error("Leaderboard is busy.");
        }
    }
    ~ScoreLock() { close(fd_); }
    ScoreLock(const ScoreLock&) = delete;
    ScoreLock& operator=(const ScoreLock&) = delete;
};

void save_score(const fs::path& path, Score new_score) {
    ScoreLock lock(path.string()+".lock");
    auto scores = load_scores(path);
    scores.push_back(std::move(new_score));
    sort_scores(scores);
    if (scores.size() > 200) scores.resize(200);
    string pattern = (path.parent_path() / ".maze-score-XXXXXX").string();
    std::vector<char> name(pattern.begin(),pattern.end());
    name.push_back(0);
    int fd = mkstemp(name.data());
    if (fd < 0) throw std::runtime_error("Cannot create leaderboard temp file.");
    FILE* output = fdopen(fd,"w");
    if (!output) {
        ::close(fd);
        std::remove(name.data());
        throw std::runtime_error("Cannot open leaderboard temp file.");
    }
    bool ok = true;
    for (const auto& s : scores) {
        std::ostringstream row;
        row << std::quoted(s.player) << ' ' << s.score << ' ' << s.sectors << ' ' << s.turns << '\n';
        if (std::fputs(row.str().c_str(),output) < 0) ok = false;
    }
    if (std::fclose(output) != 0 || !ok || std::rename(name.data(),path.c_str()) != 0) {
        std::remove(name.data());
        throw std::runtime_error("Cannot save leaderboard.");
    }
}

void print_scores(const fs::path& file) {
    auto scores = load_scores(file);
    sort_scores(scores);
    std::cout << "Rank  Score  Sectors  Turns  Runner\n";
    for (std::size_t i=0; i<std::min<std::size_t>(10,scores.size()); ++i) {
        const auto& s = scores[i];
        std::cout << std::setw(4) << i+1 << std::setw(7) << s.score << std::setw(9) << s.sectors
                  << std::setw(7) << s.turns << "  " << s.player << '\n';
    }
}

int main(int argc,char** argv) {
    try {
        const string usage = "neon-maze [--player NAME] [--level FILE] [--scores FILE] [--quiet]\n"
            "neon-maze [--scores FILE] --leaderboard | --skills\n"
            "W A S D move, . waits, skills or scores inspects, quit exits. Enter applies a line.\n";
        fs::path scores = "scores.txt";
        std::vector<fs::path> names;
        string player = "Runner";
        bool show_scores = false, show_skills = false, quiet = false;
        for (int i=1; i<argc; ++i) {
            string option = argv[i];
            if (option == "--help") { std::cout << usage; return 0; }
            if (option == "--leaderboard") show_scores = true;
            else if (option == "--skills") show_skills = true;
            else if (option == "--quiet") quiet = true;
            else if (option == "--player" || option == "--scores" || option == "--level") {
                if (++i == argc) throw std::runtime_error("Missing option value.");
                if (option == "--player") player = argv[i];
                else if (option == "--scores") scores = argv[i];
                else names.emplace_back(argv[i]);
            } else throw std::runtime_error("Unknown option: " + option);
        }
        auto tree = skill_tree();
        auto skills = [&](int xp) {
            print_skills(tree.get(),xp);
            auto [nodes,depth,leaves] = statistics(tree.get());
            std::cout << "Nodes " << nodes << "  Depth " << depth << "  Leaves " << leaves << '\n';
        };
        if (show_scores || show_skills) {
            if (show_scores) print_scores(scores);
            if (show_skills) skills(0);
            return 0;
        }
        if (!player_name(player)) throw std::runtime_error("Runner name must have 1–32 bytes and no control characters.");
        if (names.empty()) names = {"levels/01-relay.txt","levels/02-reactor.txt","levels/03-vault.txt"};
        if (names.size() > 20) throw std::runtime_error("At most 20 levels per campaign.");
        std::vector<Level> levels;
        for (const auto& path : names) {
            std::ifstream input(path);
            if (!input) throw std::runtime_error("Cannot open level: " + path.string());
            levels.push_back(Level::read(input));
        }
        int points=0, xp=0, lives=3, turns=0, cleared=0;
        std::cout << "Runner " << player << "  |  WASD / . wait / skills / scores / quit\n";
        for (const auto& level : levels) {
            Game game(level,points,xp,lives);
            game.display(cleared+1);
            string line;
            while (!game.terminal()) {
                if (!std::getline(std::cin,line) || line == "quit") {
                    std::cout << "Run aborted.\n";
                    return 0;
                }
                if (line == "skills") { skills(game.xp); continue; }
                if (line == "scores") { print_scores(scores); continue; }
                if (line.find_first_not_of("wasdWASD. ") != string::npos) {
                    std::cout << "Use WASD, ., skills, scores or quit.\n";
                    continue;
                }
                for (unsigned char key : line) {
                    if (key == ' ' || game.terminal()) continue;
                    auto index = string("wasd").find(static_cast<char>(std::tolower(key)));
                    game.step(index == string::npos ? -1 : static_cast<int>(index));
                    if (!quiet || game.terminal()) game.display(cleared+1);
                }
            }
            turns += game.turns();
            points=game.score; xp=game.xp; lives=game.lives;
            if (!lives) break;
            ++cleared;
            std::cout << "Sector clear.\n";
        }
        std::cout << (cleared == static_cast<int>(levels.size()) ? "CAMPAIGN COMPLETE" : "SIGNAL LOST")
                  << " | Score " << points << " | Sectors " << cleared << " | Turns " << turns << '\n';
        save_score(scores,{player,points,cleared,turns});
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
