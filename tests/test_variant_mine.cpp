// Модульные тесты variant_mine.hpp (резерв под обесценение финансовых вложений).
// Каждая проверка подаёт тело запроса в parse -> validate -> calculate -> to_json
// и ищет в ответе ожидаемый фрагмент. Ошибка данных даёт ответ "ERROR: <текст>".
// Код возврата 0 - все проверки пройдены, 1 - есть ошибки.
// Вывод латиницей, чтобы он читался в окне вывода Visual Studio и в журнале
// GitHub Actions на Windows при любой кодовой странице консоли.

#include "src/modules/individual/variant_mine.hpp"
#include <iostream>
#include <string>

static int g_total = 0, g_failed = 0;

static std::string run(const std::string& body) {
    TaskVariant::Input in = TaskVariant::parse(body);
    std::string err = TaskVariant::validate(in);
    if (!err.empty()) return "ERROR: " + err;
    return TaskVariant::to_json(TaskVariant::calculate(in));
}

static void check(const std::string& name, const std::string& body, const std::string& expected) {
    ++g_total;
    std::string got = run(body);
    if (got.find(expected) != std::string::npos) {
        std::cout << "[ OK ] " << name << "\n";
    } else {
        ++g_failed;
        std::cout << "[FAIL] " << name << "\n       expected: " << expected << "\n       got:      " << got << "\n";
    }
}

// Тело запроса: режим, порог и список вложений (готовые JSON-объекты через запятую).
static std::string req(int mode, const std::string& items, const std::string& threshold = "10") {
    return "{\"mode\":" + std::to_string(mode) + ",\"threshold\":" + threshold + ",\"investments\":[" + items + "]}";
}

// Вложение без резерва (первичная проверка, нужны est_prev и fall_all_year).
static std::string first(const std::string& kind, const std::string& book, const std::string& now,
                         const std::string& prev, bool fall, bool rise) {
    return "{\"kind\":" + kind + ",\"book\":" + book + ",\"reserve_old\":0,\"est_now\":" + now +
           ",\"est_prev\":" + prev + ",\"fall_all_year\":" + (fall ? "true" : "false") +
           ",\"rise_signs\":" + (rise ? "true" : "false") + "}";
}

// Вложение с резервом на начало года.
static std::string later(const std::string& kind, const std::string& book, const std::string& old,
                         const std::string& now, bool rise) {
    return "{\"kind\":" + kind + ",\"book\":" + book + ",\"reserve_old\":" + old + ",\"est_now\":" + now +
           ",\"rise_signs\":" + (rise ? "true" : "false") + "}";
}

int main() {
    std::cout << "Unit tests for variant_mine.hpp (impairment reserve)\n\n";
    // контрольный портфель из отчёта
    const std::string P = first("2", "1000000", "600000", "700000", true, false) + "," +
                          later("4", "800000", "350000", "500000", false) + "," +
                          later("3", "2000000", "500000", "1950000", false) + "," +
                          first("1", "300000", "250000", "270000", true, true);

    // --- верные данные, все режимы и все решения
    check("T01 mode 1: loan, reserve created", req(1, P), "\"reserve_new\":400000.00,\"change\":400000.00,\"decision\":\"create\"");
    check("T02 mode 1: bond, reserve decreased", req(1, P), "\"reserve_new\":300000.00,\"change\":-50000.00,\"decision\":\"decrease\"");
    check("T03 mode 1: deposit, reserve restored", req(1, P), "\"decline_percent\":2.50,\"material\":false");
    check("T04 mode 1: deposit decision restore", req(1, P), "\"change\":-500000.00,\"decision\":\"restore\"");
    check("T05 mode 1: share with rise signs, no reserve", req(1, P), "\"stable\":false,\"reserve_old\":0.00,\"reserve_new\":0.00,\"change\":0.00,\"decision\":\"none\"");
    check("T06 mode 2: totals", req(2, P), "\"count\":4,\"impaired\":2,\"book\":4100000.00,\"reserve_old\":850000.00,\"reserve_new\":700000.00");
    check("T07 mode 2: profit effect +150000", req(2, P), "\"other_expenses\":400000.00,\"other_income\":550000.00,\"profit_effect\":150000.00,\"balance_value\":3400000.00");
    check("T08 mode 3: three entries", req(3, P), "\"entries_count\":3");
    check("T09 mode 3: Dt 91.02 Kt 59", req(3, P), "{\"number\":1,\"investment\":1,\"debit\":\"91.02\",\"credit\":\"59\",\"amount\":400000.00,\"reason\":\"reserve_created\"}");
    check("T10 mode 3: Dt 59 Kt 91.01", req(3, P), "\"investment\":3,\"debit\":\"59\",\"credit\":\"91.01\",\"amount\":500000.00,\"reason\":\"reserve_restored\"");
    check("T11 decision keep", req(1, later("2", "400000", "150000", "250000", false)), "\"decision\":\"keep\"");
    check("T12 decision increase", req(1, later("1", "100000", "10000", "50000", false)), "\"change\":40000.00,\"decision\":\"increase\"");
    check("T13 threshold 40: loan restored", req(1, later("2", "400000", "150000", "250000", false), "40"), "\"decision\":\"restore\"");
    check("T14 mode 3: no entries", req(3, later("2", "400000", "150000", "250000", false)), "\"entries\":[],\"entries_count\":0");
    check("T15 rise signs with reserve: restore", req(1, later("2", "400000", "150000", "250000", true)), "\"decision\":\"restore\"");
    // --- условия п. 37 по отдельности
    check("T16 cond. 37: all three met", req(1, first("1", "200000", "150000", "170000", true, false)), "\"decision\":\"create\"");
    check("T17 cond. 37: previous decline 7.5 %", req(1, first("1", "200000", "150000", "185000", true, false)), "\"decision\":\"none\"");
    check("T18 cond. 37: not only falling", req(1, first("1", "200000", "150000", "170000", false, false)), "\"decision\":\"none\"");
    check("T19 cond. 37: rise signs", req(1, first("1", "200000", "150000", "170000", true, true)), "\"decision\":\"none\"");
    // --- границы
    check("T20 decline equals threshold 10 %", req(1, first("1", "200000", "180000", "180000", true, false)), "\"decline_percent\":10.00,\"material\":true");
    check("T21 decline 9.99 %", req(1, first("1", "100000", "90010", "90000", true, false)), "\"material\":false");
    check("T22 threshold 1 accepted", req(2, P, "1"), "\"threshold\":1");
    check("T23 threshold 50 accepted", req(2, P, "50"), "\"threshold\":50");
    check("T24 threshold 0 rejected", req(2, P, "0"), "ERROR: threshold must be an integer in [1, 50]");
    check("T25 threshold 51 rejected", req(2, P, "51"), "ERROR: threshold must be an integer in [1, 50]");
    check("T26 book 0.01 accepted", req(1, later("1", "0.01", "0.01", "0", false)), "\"book\":0.01");
    check("T27 book 100000000000 accepted", req(2, later("1", "100000000000", "1", "0", false)), "\"book\":100000000000.00");
    check("T28 book 100000000000.01 rejected", req(1, later("1", "100000000000.01", "1", "0", false)), "ERROR: investment 1: book must be in [0.01, 100000000000]");
    check("T29 est_now 0 (full impairment)", req(1, later("1", "5000", "1000", "0", false)), "\"decline_percent\":100.00");
    {
        std::string twenty, twentyOne;
        for (int k = 0; k < 21; ++k) {
            std::string it = later("3", "1000", "100", "500", false);
            if (k < 20) twenty += (k ? "," : "") + it;
            twentyOne += (k ? "," : "") + it;
        }
        check("T30 20 investments accepted", req(2, twenty), "\"count\":20");
        check("T31 21 investments rejected", req(2, twentyOne), "ERROR: investments must contain from 1 to 20 items");
    }
    check("T32 empty portfolio rejected", req(2, ""), "ERROR: investments must contain from 1 to 20 items");
    check("T33 amount 1e5 in exponent form", req(1, later("1", "1e5", "0.5e4", "4.5E4", false)), "\"book\":100000.00");
    // --- неверные данные
    check("T34 mode 4", req(4, P), "ERROR: mode must be an integer in [1, 3]");
    check("T35 kind 5", req(1, later("5", "1000", "0", "500", false)), "ERROR: investment 1: kind must be an integer in [1, 4]");
    check("T36 three decimal places", req(1, later("1", "1000.005", "0", "500", false)), "ERROR: investment 1: book must have at most 2 decimal places");
    check("T37 reserve exceeds book", req(1, later("1", "1000", "1500", "500", false)), "ERROR: investment 1: reserve_old must not exceed book");
    check("T38 negative est_now", req(1, later("1", "1000", "100", "-5", false)), "ERROR: investment 1: est_now must be in [0, 100000000000]");
    check("T39 no est_prev for first check", req(1, later("1", "1000", "0", "500", false)), "ERROR: investment 1: est_prev is required when reserve_old is 0");
    check("T40 negative est_prev", req(1, first("1", "1000", "500", "-1", true, false)),
          "ERROR: investment 1: est_prev must be in [0, 100000000000]");
    check("T41 extra est_prev when reserve exists",
          req(1, "{\"kind\":1,\"book\":1000,\"reserve_old\":100,\"est_now\":500,\"rise_signs\":false,\"est_prev\":600}"),
          "ERROR: investment 1: est_prev and fall_all_year are used only when reserve_old is 0");
    check("T42 rise_signs as 1", req(1, "{\"kind\":1,\"book\":1000,\"reserve_old\":100,\"est_now\":500,\"rise_signs\":1}"),
          "ERROR: investment 1: rise_signs must be true or false");
    check("T43 book as string", req(1, "{\"kind\":1,\"book\":\"1000\",\"reserve_old\":100,\"est_now\":500,\"rise_signs\":false}"),
          "ERROR: investment 1: book must be a number");
    check("T44 unknown field", "{\"mode\":1,\"threshold\":10,\"investments\":[],\"discount\":5}", "ERROR: unknown field 'discount'");
    check("T45 unknown field in investment", req(1, "{\"kind\":1,\"bok\":1000}"), "ERROR: investment 1: unknown field 'bok'");
    check("T46 investments is not an array", "{\"mode\":1,\"threshold\":10,\"investments\":{}}", "ERROR: investments must be an array");
    check("T47 truncated JSON", "{\"mode\":1,\"threshold\":", "ERROR: invalid JSON: unexpected end of data at position 22");
    check("T48 duplicate field", "{\"mode\":1,\"mode\":2}", "ERROR: invalid JSON: duplicate field 'mode'");
    check("T49 nesting 40 levels", std::string(40, '[') + std::string(40, ']'), "ERROR: invalid JSON: nesting is deeper than 16 levels");
    check("T50 number of 50 digits", req(1, later("1", std::string(50, '9'), "0", "0", false)), "ERROR: invalid JSON: number is too long");
    check("T51 control char in field name", "{\"a\\bb\":1}", "ERROR: unknown field 'a?b'");
    {
        std::string many = "{";
        for (int k = 0; k < 100; ++k) many += (k ? ",\"f" : "\"f") + std::to_string(k) + "\":1";
        check("T52 object with 100 fields", many + "}", "ERROR: invalid JSON: too many fields in object");
    }
    check("T53 data after JSON", "{} {}", "ERROR: invalid JSON: unexpected data after the end at position 3");
    check("T54 empty body", "", "ERROR: invalid JSON: unexpected end of data at position 0");

    std::cout << "\nTotal: " << g_total << ", passed: " << (g_total - g_failed)
              << ", failed: " << g_failed << "\n";
    return g_failed == 0 ? 0 : 1;
}
