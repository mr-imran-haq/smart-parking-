#include "ui/Console.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <stdexcept>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif

namespace sp::ui {

namespace color {
const char *reset = "\033[0m", *bold = "\033[1m", *dim = "\033[2m", *red = "\033[31m", *green = "\033[32m",
           *yellow = "\033[33m", *blue = "\033[34m", *magenta = "\033[35m", *cyan = "\033[36m", *gray = "\033[90m",
           *bgRed = "\033[41;97m", *bgGreen = "\033[42;30m";
}

void init() {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD mode = 0;
    if (GetConsoleMode(h, &mode)) SetConsoleMode(h, mode | 0x0004 /*ENABLE_VIRTUAL_TERMINAL_PROCESSING*/);
#endif
    if (std::getenv("NO_COLOR")) {
        using namespace color;
        reset = bold = dim = red = green = yellow = blue = magenta = cyan = gray = bgRed = bgGreen = "";
    }
}

void clearScreen() { std::cout << "\033[2J\033[H" << std::flush; }

void header(const std::string& title) {
    const std::string line(std::max<std::size_t>(44, title.size() + 6), '=');
    std::cout << '\n' << color::cyan << line << color::reset << '\n'
              << color::bold << "   " << title << color::reset << '\n'
              << color::cyan << line << color::reset << '\n';
}

void ok(const std::string& m) { std::cout << color::green << "[OK] " << m << color::reset << '\n'; }
void err(const std::string& m) { std::cout << color::red << "[X]  " << m << color::reset << '\n'; }
void warn(const std::string& m) { std::cout << color::yellow << "[!]  " << m << color::reset << '\n'; }
void info(const std::string& m) { std::cout << color::blue << "[i]  " << m << color::reset << '\n'; }

std::string readLine(const std::string& prompt) {
    std::cout << prompt << ": " << std::flush;
    std::string s;
    if (!std::getline(std::cin, s)) {
        std::cout << "\nInput closed. Goodbye!\n";
        std::exit(0);
    }
    const auto b = s.find_first_not_of(" \t\r\n");
    const auto e = s.find_last_not_of(" \t\r\n");
    return b == std::string::npos ? "" : s.substr(b, e - b + 1);
}

std::string readNonEmpty(const std::string& prompt) {
    for (;;) {
        std::string s = readLine(prompt);
        if (!s.empty()) return s;
        err("This field is required.");
    }
}

int readInt(const std::string& prompt, int min, int max) {
    for (;;) {
        const std::string s = readLine(prompt);
        try {
            std::size_t used = 0;
            const int v = std::stoi(s, &used);
            if (used == s.size() && v >= min && v <= max) return v;
        } catch (const std::exception&) {
        }
        err("Enter a number between " + std::to_string(min) + " and " + std::to_string(max) + ".");
    }
}

bool confirm(const std::string& prompt) {
    std::string s = readLine(prompt + " (y/n)");
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s == "y" || s == "yes";
}

void pause() { readLine(std::string(color::gray) + "Press Enter to continue..." + color::reset); }

int choose(const std::string& prompt, const std::vector<std::string>& options) {
    for (std::size_t i = 0; i < options.size(); ++i)
        std::cout << "  " << color::cyan << (i + 1) << color::reset << ". " << options[i] << '\n';
    return readInt(prompt, 1, static_cast<int>(options.size())) - 1;
}

std::string bar(double fraction, int width) {
    fraction = std::clamp(fraction, 0.0, 1.0);
    const int filled = static_cast<int>(fraction * width + 0.5);
    const char* c = fraction >= 0.9 ? color::red : fraction >= 0.75 ? color::yellow : color::green;
    std::string out = c;
    for (int i = 0; i < width; ++i) out += i < filled ? "#" : ".";
    return out + color::reset;
}

std::string money(double v) {
    char buf[32];
    std::snprintf(buf, sizeof buf, "Tk %.2f", v);
    return buf;
}

void Table::print() const {
    if (rows_.empty()) {
        warn("No data.");
        return;
    }
    std::vector<std::size_t> w(headers_.size());
    for (std::size_t i = 0; i < w.size(); ++i) {
        w[i] = headers_[i].size();
        for (const auto& r : rows_) if (i < r.size()) w[i] = std::max(w[i], r[i].size());
    }
    auto sep = [&] {
        std::cout << '+';
        for (auto x : w) std::cout << std::string(x + 2, '-') << '+';
        std::cout << '\n';
    };
    auto line = [&](const std::vector<std::string>& cells) {
        std::cout << '|';
        for (std::size_t i = 0; i < w.size(); ++i) {
            const std::string c = i < cells.size() ? cells[i] : "";
            std::cout << ' ' << c << std::string(w[i] - c.size(), ' ') << " |";
        }
        std::cout << '\n';
    };
    sep();
    std::cout << color::bold;
    line(headers_);
    std::cout << color::reset;
    sep();
    for (const auto& r : rows_) line(r);
    sep();
}

void Menu::run(const std::string& exitLabel) {
    for (;;) {
        header(title_);
        if (banner_) {
            const std::string b = banner_();
            if (!b.empty()) std::cout << b << '\n';
        }
        for (std::size_t i = 0; i < items_.size(); ++i)
            std::printf("  %s%2zu%s. %s\n", color::cyan, i + 1, color::reset, items_[i].first.c_str());
        std::printf("  %s%2d%s. %s\n", color::red, 0, color::reset, exitLabel.c_str());
        std::fflush(stdout);
        const int c = readInt("Choose", 0, static_cast<int>(items_.size()));
        if (c == 0) return;
        try {
            items_[static_cast<std::size_t>(c - 1)].second();
        } catch (const std::exception& e) {
            err(e.what());
        }
        pause();
    }
}

}  // namespace sp::ui
