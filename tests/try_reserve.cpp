// Ручная проверка модуля variant_mine.hpp без сервера.
// Вставьте тело запроса JSON (можно в несколько строк) и нажмите Enter на
// пустой строке. Программа ответит так же, как сервер на
// POST /api/v1.1/works/calc-individual: 200 и результат или 400 и причина.
// Команда exit на пустом запросе - выход.

#include "src/modules/individual/variant_mine.hpp"
#include <iostream>
#include <string>
#ifdef _WIN32
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

int main() {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
#endif
    std::cout << "Резерв под обесценение финансовых вложений: проверка модуля.\n"
                 "Вставьте JSON и нажмите Enter на пустой строке; exit - выход.\n";
    while (true) {
        std::cout << "\n> " << std::flush;
        std::string body, line;
        while (std::getline(std::cin, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (body.empty() && line == "exit") return 0;
            if (line.empty()) {
                if (body.empty()) continue;   // пустые строки до запроса пропускаются
                break;                        // пустая строка после запроса - отправить
            }
            body += line + "\n";
            std::cout << "  " << std::flush;  // приглашение для следующей строки
        }
        if (body.empty()) return 0;           // конец ввода
        TaskVariant::Input in = TaskVariant::parse(body);
        std::string err = TaskVariant::validate(in);
        if (!err.empty()) {
            JObj o;
            o.str("error", err);
            std::cout << "\n400 " << o.str() << "\n";
        } else {
            std::cout << "\n200 " << TaskVariant::to_json(TaskVariant::calculate(in)) << "\n";
        }
        if (!std::cin) return 0;
    }
}
