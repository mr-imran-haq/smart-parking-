#include "ui/Console.hpp"
#include "ui/OperatorConsole.hpp"

#include <exception>
#include <iostream>

int main() {
    sp::ui::init();
    using namespace sp::ui::color;
    std::cout << cyan << R"(
   ____                       _     ____            _    _
  / ___| _ __ ___   __ _ _ __| |_  |  _ \ __ _ _ __| | _(_)_ __   __ _
  \___ \| '_ ` _ \ / _` | '__| __| | |_) / _` | '__| |/ / | '_ \ / _` |
   ___) | | | | | | (_| | |  | |_  |  __/ (_| | |  |   <| | | | | (_| |
  |____/|_| |_| |_|\__,_|_|   \__| |_|   \__,_|_|  |_|\_\_|_| |_|\__, |
                         & Traffic Management System  v1.0       |___/
)" << reset;
    try {
        sp::OperatorConsole().run();
    } catch (const std::exception& e) {
        std::cerr << "Fatal error: " << e.what() << '\n';
        return 1;
    }
    std::cout << "Goodbye!\n";
    return 0;
}
