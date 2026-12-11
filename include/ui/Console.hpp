#pragma once
#include <functional>
#include <string>
#include <vector>

namespace sp::ui {

namespace color {
extern const char *reset, *bold, *dim, *red, *green, *yellow, *blue, *magenta, *cyan, *gray, *bgRed, *bgGreen;
}

void init();  // enables ANSI colours on Windows, honours NO_COLOR
void clearScreen();
void header(const std::string& title);
void ok(const std::string& m);
void err(const std::string& m);
void warn(const std::string& m);
void info(const std::string& m);

std::string readLine(const std::string& prompt);
std::string readNonEmpty(const std::string& prompt);
int readInt(const std::string& prompt, int min, int max);
bool confirm(const std::string& prompt);
void pause();
int choose(const std::string& prompt, const std::vector<std::string>& options);
std::string bar(double fraction, int width);
std::string money(double v);

/// Auto-sized ASCII table (fluent builder).
class Table {
public:
    explicit Table(std::vector<std::string> headers) : headers_(std::move(headers)) {}
    Table& row(std::vector<std::string> cells) {
        rows_.push_back(std::move(cells));
        return *this;
    }
    void print() const;

private:
    std::vector<std::string> headers_;
    std::vector<std::vector<std::string>> rows_;
};

/// Numbered menu loop; each option is a lambda.
class Menu {
public:
    Menu(std::string title, std::function<std::string()> banner = {})
        : title_(std::move(title)), banner_(std::move(banner)) {}
    Menu& add(std::string label, std::function<void()> action) {
        items_.emplace_back(std::move(label), std::move(action));
        return *this;
    }
    void run(const std::string& exitLabel = "Back");

private:
    std::string title_;
    std::function<std::string()> banner_;
    std::vector<std::pair<std::string, std::function<void()>>> items_;
};

}  // namespace sp::ui
