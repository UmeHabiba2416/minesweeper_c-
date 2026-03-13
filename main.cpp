/*
 * ╔══════════════════════════════════════════════════════════════╗
 * ║              MINESWEEPER — Terminal Edition                  ║
 * ║         8×8 board · 10 mines · Full flag support             ║
 * ╚══════════════════════════════════════════════════════════════╝
 *
 * Compile:  g++ -std=c++17 -o minesweeper minesweeper.cpp
 * Run:      ./minesweeper
 *
 * Controls:
 *   r c       → reveal cell at row r, col c
 *   f r c     → toggle flag at row r, col c
 *   q         → quit
 */

#include <iostream>
#include <vector>
#include <ctime>
#include <cstdlib>
#include <string>
#include <stdexcept>
#include <limits>
#include <algorithm>

// ─────────────────────────────────────────
//  Constants
// ─────────────────────────────────────────
const int  SIZE  = 8;
const int  MINES = 10;

// ANSI colour codes (gracefully ignored on Windows without VT mode)
const std::string RESET  = "\033[0m";
const std::string BOLD   = "\033[1m";
const std::string RED    = "\033[31m";
const std::string GREEN  = "\033[32m";
const std::string YELLOW = "\033[33m";
const std::string BLUE   = "\033[34m";
const std::string MAGENTA= "\033[35m";
const std::string CYAN   = "\033[36m";
const std::string WHITE  = "\033[37m";
const std::string GRAY   = "\033[90m";

// Number colours (index 1–8 maps to these)
const std::string NUM_COLOUR[9] = {
    GRAY,        // 0 – never displayed
    GREEN,       // 1
    CYAN,        // 2
    RED,         // 3
    BLUE,        // 4
    MAGENTA,     // 5
    "\033[36m",  // 6 – bright cyan
    WHITE,       // 7
    GRAY         // 8
};

// ─────────────────────────────────────────
//  Minesweeper class
// ─────────────────────────────────────────
class Minesweeper {
public:
    // Board states
    enum class Cell { HIDDEN, REVEALED, FLAGGED };

    Minesweeper() {
        minesPlaced   = false;
        gameOver      = false;
        gameWon       = false;
        flagCount     = 0;
        revealedCount = 0;

        for (int r = 0; r < SIZE; r++)
            for (int c = 0; c < SIZE; c++) {
                realBoard[r][c] = 0;
                state[r][c]     = Cell::HIDDEN;
            }
    }

    // ── Public interface ──────────────────

    bool isOver()  const { return gameOver; }
    bool isWon()   const { return gameWon;  }
    int  getFlags()const { return MINES - flagCount; }
    int  getRevealed() const { return revealedCount; }

    /*
     * reveal(r, c) — attempt to reveal a cell.
     * Returns false if a mine was hit (game over).
     */
    bool reveal(int r, int c) {
        if (!inBounds(r, c))       throw std::out_of_range("Coordinates out of range");
        if (state[r][c] == Cell::FLAGGED) { std::cout << YELLOW << "  Cell is flagged — unflag it first (f r c)\n" << RESET; return true; }
        if (state[r][c] == Cell::REVEALED){ std::cout << GRAY   << "  Cell already revealed.\n" << RESET; return true; }

        // First click: place mines safely
        if (!minesPlaced) {
            placeMines(r, c);
            calculateNumbers();
            minesPlaced = true;
        }

        if (realBoard[r][c] == -1) {
            // Boom!
            state[r][c] = Cell::REVEALED;
            gameOver = true;
            return false;
        }

        floodReveal(r, c);
        checkWin();
        return true;
    }

    /*
     * toggleFlag(r, c) — place or remove a flag.
     */
    void toggleFlag(int r, int c) {
        if (!inBounds(r, c)) throw std::out_of_range("Coordinates out of range");
        if (state[r][c] == Cell::REVEALED) { std::cout << GRAY << "  Cannot flag a revealed cell.\n" << RESET; return; }

        if (state[r][c] == Cell::FLAGGED) {
            state[r][c] = Cell::HIDDEN;
            flagCount--;
            std::cout << YELLOW << "  Flag removed at (" << r << "," << c << ")\n" << RESET;
        } else {
            state[r][c] = Cell::FLAGGED;
            flagCount++;
            std::cout << YELLOW << "  Flag placed at (" << r << "," << c << ")\n" << RESET;
        }
    }

    /*
     * displayBoard() — render the current play board.
     */
    void displayBoard(bool revealAll = false) const {
        // Column headers
        std::cout << "\n  " << GRAY << "  ";
        for (int c = 0; c < SIZE; c++) std::cout << c << " ";
        std::cout << RESET << "\n";
        std::cout << "  " << GRAY << " ┌";
        for (int c = 0; c < SIZE; c++) std::cout << "──";
        std::cout << "┐" << RESET << "\n";

        for (int r = 0; r < SIZE; r++) {
            std::cout << "  " << GRAY << r << "│" << RESET;
            for (int c = 0; c < SIZE; c++) {
                std::cout << " ";
                if (revealAll && realBoard[r][c] == -1 && state[r][c] != Cell::FLAGGED) {
                    // Show all mines at game over
                    std::cout << RED << BOLD << "✸" << RESET;
                } else {
                    printCell(r, c);
                }
            }
            std::cout << " " << GRAY << "│" << RESET << "\n";
        }

        std::cout << "  " << GRAY << "  └";
        for (int c = 0; c < SIZE; c++) std::cout << "──";
        std::cout << "┘" << RESET << "\n\n";
    }

    /*
     * displayStats() — show HUD line
     */
    void displayStats() const {
        std::cout << "  " << RED    << BOLD << "💣 Mines: " << (MINES - flagCount) << RESET
                  << "   " << GREEN << "✓ Revealed: " << revealedCount << "/" << (SIZE*SIZE - MINES) << RESET
                  << "\n\n";
    }

private:
    int  realBoard[SIZE][SIZE];  // -1 = mine, 0-8 = neighbour count
    Cell state[SIZE][SIZE];      // HIDDEN / REVEALED / FLAGGED
    bool minesPlaced;
    bool gameOver;
    bool gameWon;
    int  flagCount;
    int  revealedCount;

    // ── Private helpers ───────────────────

    bool inBounds(int r, int c) const {
        return r >= 0 && r < SIZE && c >= 0 && c < SIZE;
    }

    void placeMines(int excludeR, int excludeC) {
        int placed = 0;
        while (placed < MINES) {
            int r = rand() % SIZE;
            int c = rand() % SIZE;
            // Avoid mine on first click (safe start guarantee)
            if (realBoard[r][c] != -1 && !(r == excludeR && c == excludeC)) {
                realBoard[r][c] = -1;
                placed++;
            }
        }
    }

    void calculateNumbers() {
        for (int r = 0; r < SIZE; r++)
            for (int c = 0; c < SIZE; c++) {
                if (realBoard[r][c] == -1) continue;
                int count = 0;
                for (int i = -1; i <= 1; i++)
                    for (int j = -1; j <= 1; j++) {
                        int nr = r + i, nc = c + j;
                        if (inBounds(nr, nc) && realBoard[nr][nc] == -1)
                            count++;
                    }
                realBoard[r][c] = count;
            }
    }

    /*
     * Recursive flood-fill reveal — identical to original C++ logic,
     * but with bounds check and state guard moved into one place.
     */
    void floodReveal(int r, int c) {
        if (!inBounds(r, c))             return;
        if (state[r][c] != Cell::HIDDEN) return;

        state[r][c] = Cell::REVEALED;
        revealedCount++;

        // Cascade only on empty cells (0 adjacent mines)
        if (realBoard[r][c] == 0)
            for (int i = -1; i <= 1; i++)
                for (int j = -1; j <= 1; j++)
                    if (i != 0 || j != 0)
                        floodReveal(r + i, c + j);
    }

    void checkWin() {
        if (revealedCount == SIZE * SIZE - MINES)
            gameWon = true;
    }

    void printCell(int r, int c) const {
        switch (state[r][c]) {
            case Cell::HIDDEN:
                std::cout << GRAY << "-" << RESET;
                break;
            case Cell::FLAGGED:
                std::cout << YELLOW << BOLD << "⚑" << RESET;
                break;
            case Cell::REVEALED:
                if (realBoard[r][c] == -1) {
                    std::cout << RED << BOLD << "✸" << RESET;
                } else if (realBoard[r][c] == 0) {
                    std::cout << " ";
                } else {
                    int n = realBoard[r][c];
                    std::cout << NUM_COLOUR[n] << BOLD << n << RESET;
                }
                break;
        }
    }
};

// ─────────────────────────────────────────
//  Helpers
// ─────────────────────────────────────────
void clearScreen() {
#ifdef _WIN32
    system("cls");
#else
    system("clear");
#endif
}

void printBanner() {
    std::cout << CYAN << BOLD
              << "\n  ╔══════════════════════════════╗\n"
              << "  ║      M I N E S W E E P E R  ║\n"
              << "  ╚══════════════════════════════╝\n" << RESET;
}

void printHelp() {
    std::cout << GRAY
              << "  Commands:\n"
              << "    r c     → reveal cell at row r, col c\n"
              << "    f r c   → toggle flag at row r, col c\n"
              << "    n       → new game\n"
              << "    q       → quit\n\n" << RESET;
}

// ─────────────────────────────────────────
//  Main
// ─────────────────────────────────────────
int main() {
    srand(static_cast<unsigned int>(time(nullptr)));

    bool running = true;

    while (running) {
        clearScreen();
        printBanner();
        printHelp();

        Minesweeper game;
        bool inGame = true;

        while (inGame) {
            game.displayStats();
            game.displayBoard();

            std::cout << "  " << BOLD << "> " << RESET;
            std::string cmd;
            if (!(std::cin >> cmd)) { running = false; break; }

            // ── Parse commands ──
            if (cmd == "q" || cmd == "Q") {
                running = false;
                inGame  = false;

            } else if (cmd == "n" || cmd == "N") {
                inGame = false; // restart loop

            } else if (cmd == "f" || cmd == "F") {
                int r, c;
                if (!(std::cin >> r >> c)) {
                    std::cin.clear();
                    std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
                    std::cout << RED << "  Usage: f <row> <col>\n" << RESET;
                    continue;
                }
                try { game.toggleFlag(r, c); }
                catch (const std::out_of_range& e) { std::cout << RED << "  " << e.what() << "\n" << RESET; }

            } else {
                // Treat first token as row
                int r, c;
                try { r = std::stoi(cmd); }
                catch (...) { std::cout << RED << "  Unknown command. Type 'f r c' to flag, or 'r c' to reveal.\n" << RESET; continue; }
                if (!(std::cin >> c)) {
                    std::cin.clear();
                    std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
                    std::cout << RED << "  Usage: <row> <col>\n" << RESET;
                    continue;
                }
                try {
                    bool alive = game.reveal(r, c);
                    if (!alive) {
                        clearScreen();
                        printBanner();
                        std::cout << RED << BOLD << "\n  💥  BOOM! You hit a mine!\n\n" << RESET;
                        game.displayBoard(true); // reveal all mines

                        std::cout << "  " << YELLOW << "Play again? (y/n): " << RESET;
                        char ch; std::cin >> ch;
                        inGame  = (ch == 'y' || ch == 'Y');
                        running = inGame || false;
                        if (!inGame) running = (ch == 'y' || ch == 'Y') ? true : false;
                        // If 'n', exit outer loop too
                        if (ch != 'y' && ch != 'Y') running = false;
                    } else if (game.isWon()) {
                        clearScreen();
                        printBanner();
                        std::cout << GREEN << BOLD << "\n  🏆  YOU WIN! All mines cleared!\n\n" << RESET;
                        game.displayBoard(true);

                        std::cout << "  " << YELLOW << "Play again? (y/n): " << RESET;
                        char ch; std::cin >> ch;
                        inGame  = (ch == 'y' || ch == 'Y');
                        if (!inGame) running = false;
                    }
                } catch (const std::out_of_range& e) {
                    std::cout << RED << "  " << e.what() << "\n" << RESET;
                }
            }
        }
    }

    std::cout << CYAN << "\n  Thanks for playing. Stay safe out there.\n\n" << RESET;
    return 0;
}
