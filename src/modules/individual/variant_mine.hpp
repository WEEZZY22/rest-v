#pragma once
// ============================================================================
// Индивидуальное задание: «Система расчета резервов на обесценение
// финансовых вложений». Хатунцев Н. А., группа УИБО-04-25.
//
// Модуль проверяет портфель вложений, по которым не определяется текущая
// рыночная стоимость (доли, займы, депозиты, долговые бумаги), на устойчивое
// снижение стоимости по п. 37-40 ПБУ 19/02 и решает, нужно ли создать,
// доначислить, уменьшить или восстановить резерв (счёт 59).
//
// Режимы (поле mode):
//   1 - проверка каждого вложения;
//   2 - итоги по портфелю и влияние на прибыль;
//   3 - бухгалтерские проводки на 31 декабря.
//
// Деньги хранятся в копейках в long long. Числа из JSON переводятся в копейки
// по их записи (цифры, точка, порядок), без double, поэтому 0.1 + 0.2 здесь
// ровно 0.30.
// ============================================================================

#include "../../json.hpp"
#include <string>
#include <vector>
#include <utility>

namespace TaskVariant {

    // ------------------------------------------------------------------ константы
    const long long MAX_SUM       = 10000000000000LL;  // 100 млрд руб. в копейках
    const int       MAX_ITEMS     = 20;                // вложений в портфеле
    const int       MIN_THRESHOLD = 1;                 // порог существенности, %
    const int       MAX_THRESHOLD = 50;
    const int       MAX_NESTING   = 16;                // вложенность JSON
    const size_t    MAX_MEMBERS   = 64;                // полей объекта / элементов массива
    const size_t    MAX_NUMBER    = 40;                // длина записи числа, символов

    // ======================================================== 1. лексический разбор
    enum class Tok { LBrace, RBrace, LBracket, RBracket, Colon, Comma,
                     String, Number, True, False, Null, End, Bad };

    struct Token {
        Tok type = Tok::End;
        std::string text;   // строка без кавычек или запись числа
        size_t pos = 0;     // позиция начала в теле запроса
    };

    class Lexer {
    public:
        explicit Lexer(const std::string& src) : s(src) {}

        // Следующая лексема. При ошибке type = Bad, text - причина.
        Token next() {
            while (i < s.size() && (s[i] == ' ' || s[i] == '\t' || s[i] == '\n' || s[i] == '\r')) ++i;
            Token t;
            t.pos = i;
            if (i >= s.size()) { t.type = Tok::End; return t; }
            char c = s[i];
            switch (c) {
                case '{': ++i; t.type = Tok::LBrace;   return t;
                case '}': ++i; t.type = Tok::RBrace;   return t;
                case '[': ++i; t.type = Tok::LBracket; return t;
                case ']': ++i; t.type = Tok::RBracket; return t;
                case ':': ++i; t.type = Tok::Colon;    return t;
                case ',': ++i; t.type = Tok::Comma;    return t;
                case '"': return stringToken(t);
                default: break;
            }
            if (c == '-' || (c >= '0' && c <= '9')) return numberToken(t);
            if (word("true"))  { t.type = Tok::True;  return t; }
            if (word("false")) { t.type = Tok::False; return t; }
            if (word("null"))  { t.type = Tok::Null;  return t; }
            return bad(t, "unexpected character");
        }

    private:
        const std::string& s;
        size_t i = 0;

        static Token bad(Token t, const char* why) { t.type = Tok::Bad; t.text = why; return t; }

        bool word(const char* w) {
            size_t n = 0;
            while (w[n]) ++n;
            if (s.compare(i, n, w) != 0) return false;
            i += n;
            return true;
        }

        static int hex(char c) {
            if (c >= '0' && c <= '9') return c - '0';
            if (c >= 'a' && c <= 'f') return c - 'a' + 10;
            if (c >= 'A' && c <= 'F') return c - 'A' + 10;
            return -1;
        }

        Token stringToken(Token t) {
            ++i;  // открывающая кавычка
            while (true) {
                if (i >= s.size()) return bad(t, "unterminated string");
                unsigned char c = static_cast<unsigned char>(s[i]);
                if (c == '"') { ++i; break; }
                if (c < 0x20) return bad(t, "control character in string");
                if (c != '\\') { t.text += s[i++]; continue; }
                if (++i >= s.size()) return bad(t, "unterminated string");
                char e = s[i++];
                switch (e) {
                    case '"': t.text += '"';  break;
                    case '\\': t.text += '\\'; break;
                    case '/': t.text += '/';  break;
                    case 'b': t.text += '\b'; break;
                    case 'f': t.text += '\f'; break;
                    case 'n': t.text += '\n'; break;
                    case 'r': t.text += '\r'; break;
                    case 't': t.text += '\t'; break;
                    case 'u': {
                        unsigned code = 0;
                        for (int k = 0; k < 4; ++k) {
                            int h = (i < s.size()) ? hex(s[i]) : -1;
                            if (h < 0) return bad(t, "invalid \\u escape");
                            code = code * 16 + static_cast<unsigned>(h);
                            ++i;
                        }
                        // символ в UTF-8; половинки суррогатных пар заменяются на '?'
                        if (code >= 0xD800 && code <= 0xDFFF) t.text += '?';
                        else if (code < 0x80) t.text += static_cast<char>(code);
                        else if (code < 0x800) {
                            t.text += static_cast<char>(0xC0 | (code >> 6));
                            t.text += static_cast<char>(0x80 | (code & 0x3F));
                        } else {
                            t.text += static_cast<char>(0xE0 | (code >> 12));
                            t.text += static_cast<char>(0x80 | ((code >> 6) & 0x3F));
                            t.text += static_cast<char>(0x80 | (code & 0x3F));
                        }
                        break;
                    }
                    default: return bad(t, "invalid escape in string");
                }
            }
            t.type = Tok::String;
            return t;
        }

        // Число по грамматике JSON: -?(0|[1-9][0-9]*)(.[0-9]+)?([eE][+-]?[0-9]+)?
        Token numberToken(Token t) {
            size_t start = i;
            auto digits = [&]() { size_t b = i; while (i < s.size() && s[i] >= '0' && s[i] <= '9') ++i; return i - b; };
            if (s[i] == '-') ++i;
            if (i < s.size() && s[i] == '0') ++i;
            else if (digits() == 0) return bad(t, "invalid number");
            if (i < s.size() && s[i] == '.') { ++i; if (digits() == 0) return bad(t, "invalid number"); }
            if (i < s.size() && (s[i] == 'e' || s[i] == 'E')) {
                ++i;
                if (i < s.size() && (s[i] == '+' || s[i] == '-')) ++i;
                if (digits() == 0) return bad(t, "invalid number");
            }
            if (i - start > MAX_NUMBER) return bad(t, "number is too long");
            t.type = Tok::Number;
            t.text = s.substr(start, i - start);
            return t;
        }
    };

    // ======================================================== 2. дерево JSON
    struct Node {
        enum class Type { Null, Bool, Number, String, Array, Object } type = Type::Null;
        bool flag = false;                                  // Bool
        std::string text;                                   // Number (запись) или String
        std::vector<Node> list;                             // Array
        std::vector<std::pair<std::string, Node>> members;  // Object, в порядке записи

        const Node* find(const std::string& key) const {
            for (const auto& m : members) if (m.first == key) return &m.second;
            return nullptr;
        }
    };

    // Имя поля для текста ошибки: без управляющих символов, не длиннее 40 байт.
    inline std::string printable(const std::string& s) {
        std::string r;
        for (char ch : s) r += (static_cast<unsigned char>(ch) < 0x20 || ch == 0x7f) ? '?' : ch;
        if (r.size() > 40) {
            size_t n = 40;
            while (n > 0 && (static_cast<unsigned char>(r[n]) & 0xC0) == 0x80) --n;  // не рвать символ UTF-8
            r = r.substr(0, n) + "...";
        }
        return r;
    }

    // Рекурсивный разбор по лексемам.
    class Parser {
    public:
        explicit Parser(const std::string& body) : lx(body) { cur = lx.next(); }

        bool parse(Node& root, std::string& err) {
            if (!value(root, 1)) { err = "invalid JSON: " + why + " at position " + std::to_string(where); return false; }
            if (cur.type != Tok::End) {
                err = "invalid JSON: unexpected data after the end at position " + std::to_string(cur.pos);
                return false;
            }
            return true;
        }

    private:
        Lexer lx;
        Token cur;
        std::string why;
        size_t where = 0;

        bool fail(const std::string& w) {
            if (why.empty()) { why = w; where = cur.pos; }
            return false;
        }
        bool expect(Tok t, const char* what) {
            if (cur.type == Tok::Bad) return fail(cur.text);
            if (cur.type != t) return fail(std::string(what) + " expected");
            cur = lx.next();
            return true;
        }

        bool value(Node& n, int depth) {
            if (depth > MAX_NESTING) return fail("nesting is deeper than 16 levels");
            switch (cur.type) {
                case Tok::LBrace:   return object(n, depth);
                case Tok::LBracket: return array(n, depth);
                case Tok::String: n.type = Node::Type::String; n.text = cur.text; break;
                case Tok::Number: n.type = Node::Type::Number; n.text = cur.text; break;
                case Tok::True:   n.type = Node::Type::Bool; n.flag = true;  break;
                case Tok::False:  n.type = Node::Type::Bool; n.flag = false; break;
                case Tok::Null:   n.type = Node::Type::Null; break;
                case Tok::End:    return fail("unexpected end of data");
                case Tok::Bad:    return fail(cur.text);
                default:          return fail("value expected");
            }
            cur = lx.next();
            return true;
        }

        bool object(Node& n, int depth) {
            n.type = Node::Type::Object;
            cur = lx.next();                       // после '{'
            if (cur.type == Tok::RBrace) { cur = lx.next(); return true; }
            while (true) {
                if (cur.type == Tok::Bad) return fail(cur.text);
                if (cur.type != Tok::String) return fail("field name expected");
                if (n.members.size() >= MAX_MEMBERS) return fail("too many fields in object");
                std::string key = cur.text;
                if (n.find(key)) return fail("duplicate field '" + printable(key) + "'");
                cur = lx.next();
                if (!expect(Tok::Colon, "':'")) return false;
                Node item;
                if (!value(item, depth + 1)) return false;
                n.members.emplace_back(key, std::move(item));
                if (cur.type == Tok::Comma) { cur = lx.next(); continue; }
                return expect(Tok::RBrace, "',' or '}'");
            }
        }

        bool array(Node& n, int depth) {
            n.type = Node::Type::Array;
            cur = lx.next();                       // после '['
            if (cur.type == Tok::RBracket) { cur = lx.next(); return true; }
            while (true) {
                if (n.list.size() >= MAX_MEMBERS) return fail("too many items in array");
                Node item;
                if (!value(item, depth + 1)) return false;
                n.list.push_back(std::move(item));
                if (cur.type == Tok::Comma) { cur = lx.next(); continue; }
                return expect(Tok::RBracket, "',' or ']'");
            }
        }
    };

    // ======================================================== 3. числа по их записи
    enum class Num { Ok, TooPrecise, TooLarge };

    // Запись числа JSON -> целое, умноженное на 10^scale (scale = 2 - копейки,
    // scale = 0 - целое). Отрицательные числа разрешены; диапазон проверяет validate.
    inline Num scaled(const std::string& lit, int scale, long long& out) {
        size_t p = 0;
        bool neg = false;
        if (lit[p] == '-') { neg = true; ++p; }
        std::string digits;                        // все цифры мантиссы подряд
        int fracLen = 0;
        while (p < lit.size() && lit[p] >= '0' && lit[p] <= '9') digits += lit[p++];
        if (p < lit.size() && lit[p] == '.') {
            ++p;
            while (p < lit.size() && lit[p] >= '0' && lit[p] <= '9') { digits += lit[p++]; ++fracLen; }
        }
        long long exp = 0;
        if (p < lit.size() && (lit[p] == 'e' || lit[p] == 'E')) {
            ++p;
            bool eneg = false;
            if (lit[p] == '+' || lit[p] == '-') eneg = (lit[p++] == '-');
            while (p < lit.size()) {
                exp = exp * 10 + (lit[p++] - '0');
                if (exp > 100000) exp = 100000;    // запись не длиннее 40 символов, но порог не мешает
            }
            if (eneg) exp = -exp;
        }
        size_t nz = digits.find_first_not_of('0');
        if (nz == std::string::npos) { out = 0; return Num::Ok; }   // ноль в любой записи
        digits = digits.substr(nz);
        long long shift = exp - fracLen + scale;   // сдвиг десятичной точки
        if (shift < 0) {
            long long cut = -shift;
            if (cut >= static_cast<long long>(digits.size())) return Num::TooPrecise;
            for (size_t k = digits.size() - static_cast<size_t>(cut); k < digits.size(); ++k)
                if (digits[k] != '0') return Num::TooPrecise;
            digits.resize(digits.size() - static_cast<size_t>(cut));
        } else {
            if (static_cast<long long>(digits.size()) + shift > 18) return Num::TooLarge;
            digits.append(static_cast<size_t>(shift), '0');
        }
        if (digits.size() > 18) return Num::TooLarge;
        long long v = 0;
        for (char d : digits) v = v * 10 + (d - '0');
        out = neg ? -v : v;
        return Num::Ok;
    }

    // ======================================================== 4. данные модуля
    enum class Kind { Share = 1, Loan, Deposit, Bond };
    enum class Decision { None, Create, Increase, Decrease, Restore, Keep };

    struct Item {
        int kind = 0;
        long long book = 0;          // учётная стоимость, коп.
        long long reserve_old = 0;   // резерв на начало года, коп.
        long long est_now = 0;       // расчётная стоимость на 31.12, коп.
        long long est_prev = 0;      // расчётная стоимость на прошлую отчётную дату, коп.
        bool fall_all_year = false;  // весь год стоимость только снижалась
        bool rise_signs = false;     // есть признаки роста стоимости
        bool has_prev = false;       // поля est_prev и fall_all_year были в запросе
        bool has_fall = false;
    };

    struct Input {
        int mode = 0;
        int threshold = 0;           // порог существенности, %
        std::vector<Item> items;
        std::string error;           // ошибка разбора; пусто - разбор удался
    };

    struct Result {                  // проверка одного вложения
        long long decline100 = 0;    // снижение в сотых долях процента
        bool material = false;       // снижение не меньше порога
        bool stable = false;         // снижение устойчивое
        long long reserve_new = 0;
        long long change = 0;        // > 0 - расход, < 0 - доход
        long long balance = 0;       // стоимость в балансе
        Decision decision = Decision::None;
    };

    struct Totals {
        int impaired = 0;
        long long book = 0, reserve_old = 0, reserve_new = 0;
        long long expense = 0, income = 0, effect = 0, balance = 0;
    };

    struct Entry {                   // проводка
        int item = 0;                // номер вложения (с 1)
        bool expense = false;        // Дт 91.02 Кт 59; иначе Дт 59 Кт 91.01
        long long amount = 0;
        Decision decision = Decision::None;
    };

    struct Output {
        int mode = 0;
        int threshold = 0;
        std::vector<Item> items;
        std::vector<Result> results;
        Totals totals;
        std::vector<Entry> entries;
    };

    // ======================================================== 5. чтение полей
    // Читает обязательное или необязательное число поля key объекта obj.
    // Возвращает false и пишет err, если поле обязательно и его нет или запись неверна.
    inline bool readNumber(const Node& obj, const char* key, const std::string& who, int scale,
                           bool required, long long& out, bool& present, std::string& err) {
        const Node* n = obj.find(key);
        present = (n != nullptr);
        if (!n) {
            if (required) err = who + key + " is required";
            return !required;
        }
        if (n->type != Node::Type::Number) { err = who + key + " must be a number"; return false; }
        switch (scaled(n->text, scale, out)) {
            case Num::Ok: return true;
            case Num::TooPrecise:
                err = who + key + (scale == 0 ? " must be an integer" : " must have at most 2 decimal places");
                return false;
            case Num::TooLarge:
                err = who + key + " is too large";
                return false;
        }
        return false;
    }

    inline bool readBool(const Node& obj, const char* key, const std::string& who, bool required,
                         bool& out, bool& present, std::string& err) {
        const Node* n = obj.find(key);
        present = (n != nullptr);
        if (!n) {
            if (required) err = who + key + " is required";
            return !required;
        }
        if (n->type != Node::Type::Bool) { err = who + key + " must be true or false"; return false; }
        out = n->flag;
        return true;
    }

    // Все поля объекта должны быть из списка allowed.
    inline bool onlyKnown(const Node& obj, const std::vector<std::string>& allowed,
                          const std::string& who, std::string& err) {
        for (const auto& m : obj.members) {
            bool ok = false;
            for (const auto& a : allowed) if (m.first == a) { ok = true; break; }
            if (!ok) { err = who + "unknown field '" + printable(m.first) + "'"; return false; }
        }
        return true;
    }

    // ======================================================== 6. parse
    inline Input parse(const std::string& body) {
        Input in;
        Node root;
        if (!Parser(body).parse(root, in.error)) return in;
        if (root.type != Node::Type::Object) { in.error = "request body must be a JSON object"; return in; }
        if (!onlyKnown(root, {"mode", "threshold", "investments"}, "", in.error)) return in;

        long long v = 0;
        bool present = false;
        if (!readNumber(root, "mode", "", 0, true, v, present, in.error)) return in;
        in.mode = (v >= 0 && v <= 100) ? static_cast<int>(v) : -1;       // -1 отвергнет validate
        if (!readNumber(root, "threshold", "", 0, true, v, present, in.error)) return in;
        in.threshold = (v >= 0 && v <= 100) ? static_cast<int>(v) : -1;

        const Node* list = root.find("investments");
        if (!list) { in.error = "investments is required"; return in; }
        if (list->type != Node::Type::Array) { in.error = "investments must be an array"; return in; }

        for (size_t k = 0; k < list->list.size(); ++k) {
            const Node& o = list->list[k];
            std::string who = "investment " + std::to_string(k + 1) + ": ";
            if (o.type != Node::Type::Object) { in.error = who + "must be an object"; return in; }
            if (!onlyKnown(o, {"kind", "book", "reserve_old", "est_now", "est_prev", "fall_all_year", "rise_signs"},
                           who, in.error)) return in;
            Item it;
            if (!readNumber(o, "kind", who, 0, true, v, present, in.error)) return in;
            it.kind = (v >= 0 && v <= 100) ? static_cast<int>(v) : -1;
            if (!readNumber(o, "book", who, 2, true, it.book, present, in.error)) return in;
            if (!readNumber(o, "reserve_old", who, 2, true, it.reserve_old, present, in.error)) return in;
            if (!readNumber(o, "est_now", who, 2, true, it.est_now, present, in.error)) return in;
            if (!readBool(o, "rise_signs", who, true, it.rise_signs, present, in.error)) return in;
            if (!readNumber(o, "est_prev", who, 2, false, it.est_prev, it.has_prev, in.error)) return in;
            if (!readBool(o, "fall_all_year", who, false, it.fall_all_year, it.has_fall, in.error)) return in;
            in.items.push_back(it);
        }
        return in;
    }

    // ======================================================== 7. validate
    inline std::string inRange(long long v, long long lo, long long hi, const std::string& name, const char* text) {
        if (v < lo || v > hi) return name + " must be in " + text;
        return "";
    }

    inline std::string validate(const Input& in) {
        if (!in.error.empty()) return in.error;
        if (in.mode < 1 || in.mode > 3) return "mode must be an integer in [1, 3]";
        if (in.threshold < MIN_THRESHOLD || in.threshold > MAX_THRESHOLD)
            return "threshold must be an integer in [1, 50]";
        if (in.items.empty() || in.items.size() > static_cast<size_t>(MAX_ITEMS))
            return "investments must contain from 1 to 20 items";
        for (size_t k = 0; k < in.items.size(); ++k) {
            const Item& it = in.items[k];
            std::string who = "investment " + std::to_string(k + 1) + ": ";
            std::string e;
            if (it.kind < 1 || it.kind > 4) return who + "kind must be an integer in [1, 4]";
            if (!(e = inRange(it.book, 1, MAX_SUM, who + "book", "[0.01, 100000000000]")).empty()) return e;
            if (it.reserve_old < 0) return who + "reserve_old must not be negative";
            if (it.reserve_old > it.book) return who + "reserve_old must not exceed book";
            if (!(e = inRange(it.est_now, 0, MAX_SUM, who + "est_now", "[0, 100000000000]")).empty()) return e;
            if (it.reserve_old == 0) {
                // первичное признание резерва: нужны условия п. 37 ПБУ 19/02
                if (!it.has_prev) return who + "est_prev is required when reserve_old is 0";
                if (!it.has_fall) return who + "fall_all_year is required when reserve_old is 0";
                if (!(e = inRange(it.est_prev, 0, MAX_SUM, who + "est_prev", "[0, 100000000000]")).empty()) return e;
            } else if (it.has_prev || it.has_fall) {
                return who + "est_prev and fall_all_year are used only when reserve_old is 0";
            }
        }
        return "";
    }

    // ======================================================== 8. расчёт
    // Снижение в сотых долях процента с округлением до ближайшего; 0, если роста нет.
    inline long long decline100(long long book, long long est) {
        if (est >= book) return 0;
        return ((book - est) * 10000 + book / 2) / book;
    }

    // Снижение существенно, если (УС - РС) * 100 >= УС * П (без деления).
    inline bool isMaterial(long long book, long long est, int threshold) {
        return est < book && (book - est) * 100 >= book * threshold;
    }

    inline Decision decide(long long reserveOld, long long reserveNew) {
        if (reserveOld == 0) return reserveNew > 0 ? Decision::Create : Decision::None;
        if (reserveNew == 0) return Decision::Restore;
        if (reserveNew > reserveOld) return Decision::Increase;
        if (reserveNew < reserveOld) return Decision::Decrease;
        return Decision::Keep;
    }

    // Проверка одного вложения по п. 37-40 ПБУ 19/02.
    inline Result evaluate(const Item& it, int threshold) {
        Result r;
        r.decline100 = decline100(it.book, it.est_now);
        r.material = isMaterial(it.book, it.est_now, threshold);
        if (it.reserve_old == 0)   // первичное признание: все три условия п. 37
            r.stable = r.material && isMaterial(it.book, it.est_prev, threshold) &&
                       it.fall_all_year && !it.rise_signs;
        else                       // резерв уже есть: проверка на 31.12 (п. 38-40)
            r.stable = r.material && !it.rise_signs;
        r.reserve_new = r.stable ? it.book - it.est_now : 0;
        r.change = r.reserve_new - it.reserve_old;
        r.balance = it.book - r.reserve_new;
        r.decision = decide(it.reserve_old, r.reserve_new);
        return r;
    }

    inline Output calculate(const Input& in) {
        Output out;
        out.mode = in.mode;
        out.threshold = in.threshold;
        out.items = in.items;
        Totals& t = out.totals;
        for (size_t k = 0; k < in.items.size(); ++k) {
            Result r = evaluate(in.items[k], in.threshold);
            out.results.push_back(r);
            t.book += in.items[k].book;
            t.reserve_old += in.items[k].reserve_old;
            t.reserve_new += r.reserve_new;
            if (r.stable) ++t.impaired;
            if (r.change > 0) t.expense += r.change;
            if (r.change < 0) t.income -= r.change;
            if (r.change != 0) {
                Entry e;
                e.item = static_cast<int>(k) + 1;
                e.expense = r.change > 0;
                e.amount = r.change > 0 ? r.change : -r.change;
                e.decision = r.decision;
                out.entries.push_back(e);
            }
        }
        t.effect = t.income - t.expense;
        t.balance = t.book - t.reserve_new;
        return out;
    }

    // ======================================================== 9. ответ JSON
    // Копейки -> "1234.56"; сотые доли процента -> "12.34".
    inline std::string money(long long kop) {
        std::string sign = kop < 0 ? "-" : "";
        if (kop < 0) kop = -kop;
        long long rub = kop / 100, cents = kop % 100;
        return sign + std::to_string(rub) + "." + (cents < 10 ? "0" : "") + std::to_string(cents);
    }

    inline std::string modeName(int mode) {
        switch (mode) {
            case 1: return "checks";
            case 2: return "totals";
            case 3: return "entries";
        }
        return "unknown";
    }

    inline std::string kindName(int kind) {
        switch (static_cast<Kind>(kind)) {
            case Kind::Share:   return "share";
            case Kind::Loan:    return "loan";
            case Kind::Deposit: return "deposit";
            case Kind::Bond:    return "bond";
        }
        return "unknown";
    }

    inline std::string decisionName(Decision d) {
        switch (d) {
            case Decision::None:     return "none";
            case Decision::Create:   return "create";
            case Decision::Increase: return "increase";
            case Decision::Decrease: return "decrease";
            case Decision::Restore:  return "restore";
            case Decision::Keep:     return "keep";
        }
        return "none";
    }

    inline std::string reasonName(Decision d) {
        switch (d) {
            case Decision::Create:   return "reserve_created";
            case Decision::Increase: return "reserve_increased";
            case Decision::Decrease: return "reserve_decreased";
            case Decision::Restore:  return "reserve_restored";
            default:                 return "";
        }
    }

    inline std::string checkJson(int number, const Item& it, const Result& r) {
        JObj o;
        o.int_("number", number);
        o.str("kind", kindName(it.kind));
        o.raw("book", money(it.book));
        o.raw("est_now", money(it.est_now));
        o.raw("decline_percent", money(r.decline100));
        o.raw("material", r.material ? "true" : "false");
        o.raw("stable", r.stable ? "true" : "false");
        o.raw("reserve_old", money(it.reserve_old));
        o.raw("reserve_new", money(r.reserve_new));
        o.raw("change", money(r.change));
        o.str("decision", decisionName(r.decision));
        o.raw("balance_value", money(r.balance));
        return o.str();
    }

    inline std::string to_json(const Output& out) {
        JObj o;
        o.int_("mode", out.mode);
        o.str("mode_name", modeName(out.mode));
        o.int_("threshold", out.threshold);
        switch (out.mode) {
            case 1: {
                JArr a;
                for (size_t k = 0; k < out.results.size(); ++k)
                    a.add(checkJson(static_cast<int>(k) + 1, out.items[k], out.results[k]));
                o.raw("investments", a.str());
                break;
            }
            case 2: {
                const Totals& t = out.totals;
                JObj s;
                s.int_("count", static_cast<long long>(out.items.size()));
                s.int_("impaired", t.impaired);
                s.raw("book", money(t.book));
                s.raw("reserve_old", money(t.reserve_old));
                s.raw("reserve_new", money(t.reserve_new));
                s.raw("other_expenses", money(t.expense));
                s.raw("other_income", money(t.income));
                s.raw("profit_effect", money(t.effect));
                s.raw("balance_value", money(t.balance));
                o.raw("totals", s.str());
                break;
            }
            case 3: {
                JArr a;
                int n = 0;
                for (const Entry& e : out.entries) {
                    JObj x;
                    x.int_("number", ++n);
                    x.int_("investment", e.item);
                    x.str("debit", e.expense ? "91.02" : "59");
                    x.str("credit", e.expense ? "59" : "91.01");
                    x.raw("amount", money(e.amount));
                    x.str("reason", reasonName(e.decision));
                    a.add(x.str());
                }
                o.raw("entries", a.str());
                o.int_("entries_count", n);
                break;
            }
            default:
                break;
        }
        return o.str();
    }

} // namespace TaskVariant
