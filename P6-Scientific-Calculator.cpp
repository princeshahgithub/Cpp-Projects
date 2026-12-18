// #7
#include <cctype>
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

struct InputClosed {};

std::string trim(const std::string& text) {
    std::size_t first = 0;
    while (first < text.size() && std::isspace(static_cast<unsigned char>(text[first]))) first++;
    std::size_t last = text.size();
    while (last > first && std::isspace(static_cast<unsigned char>(text[last - 1]))) last--;
    return text.substr(first, last - first);
}

std::string readLine(const std::string& prompt) {
    std::cout << prompt;
    std::string line;
    if (!std::getline(std::cin, line)) throw InputClosed{};
    return trim(line);
}

long long readInteger(const std::string& prompt, long long low, long long high) {
    while (true) {
        std::string value = readLine(prompt);
        try {
            std::size_t used = 0;
            long long number = std::stoll(value, &used);
            if (used == value.size() && number >= low && number <= high) return number;
        } catch (...) {
        }
        std::cout << "Please enter a whole number from " << low << " to " << high << ".\n";
    }
}

class Parser {
public:
    explicit Parser(std::string text) : text_(std::move(text)) {}

    double parse() {
        double value = parseExpression();
        skipSpaces();
        if (pos_ != text_.size()) fail("unexpected character '" + std::string(1, text_[pos_]) + "'");
        return value;
    }

private:
    std::string text_;
    std::size_t pos_ = 0;

    [[noreturn]] void fail(const std::string& message) const {
        throw std::runtime_error(message + " at position " + std::to_string(pos_ + 1));
    }

    void skipSpaces() {
        while (pos_ < text_.size() && std::isspace(static_cast<unsigned char>(text_[pos_]))) pos_++;
    }

    bool consume(char expected) {
        skipSpaces();
        if (pos_ < text_.size() && text_[pos_] == expected) {
            pos_++;
            return true;
        }
        return false;
    }

    double parseExpression() {
        double value = parseTerm();
        while (true) {
            if (consume('+')) value += parseTerm();
            else if (consume('-')) value -= parseTerm();
            else return value;
        }
    }

    double parseTerm() {
        double value = parsePower();
        while (true) {
            if (consume('*')) value *= parsePower();
            else if (consume('/')) {
                double divisor = parsePower();
                if (divisor == 0) fail("division by zero");
                value /= divisor;
            } else if (consume('%')) {
                double divisor = parsePower();
                if (divisor == 0) fail("modulo by zero");
                value = std::fmod(value, divisor);
            } else return value;
        }
    }

    double parsePower() {
        double base = parseUnary();
        if (consume('^')) {
            double exponent = parsePower();
            double result = std::pow(base, exponent);
            if (!std::isfinite(result)) fail("power result is not a finite number");
            return result;
        }
        return base;
    }

    double parseUnary() {
        if (consume('+')) return parseUnary();
        if (consume('-')) return -parseUnary();
        return parsePrimary();
    }

    double parsePrimary() {
        skipSpaces();
        if (pos_ >= text_.size()) fail("unexpected end of expression");
        if (consume('(')) {
            double value = parseExpression();
            if (!consume(')')) fail("missing closing parenthesis");
            return value;
        }
        if (std::isdigit(static_cast<unsigned char>(text_[pos_])) || text_[pos_] == '.') {
            std::size_t start = pos_;
            bool dotSeen = false;
            while (pos_ < text_.size() &&
                   (std::isdigit(static_cast<unsigned char>(text_[pos_])) || text_[pos_] == '.')) {
                if (text_[pos_] == '.') {
                    if (dotSeen) fail("invalid number");
                    dotSeen = true;
                }
                pos_++;
            }
            return std::stod(text_.substr(start, pos_ - start));
        }
        if (std::isalpha(static_cast<unsigned char>(text_[pos_]))) {
            std::size_t start = pos_;
            while (pos_ < text_.size() && std::isalpha(static_cast<unsigned char>(text_[pos_]))) pos_++;
            std::string name = text_.substr(start, pos_ - start);
            if (name == "pi") return 3.141592653589793;
            if (name == "e") return 2.718281828459045;
            if (!consume('(')) fail("unknown name '" + name + "'");
            double argument = parseExpression();
            if (!consume(')')) fail("missing closing parenthesis after " + name);
            return applyFunction(name, argument);
        }
        fail("unexpected character '" + std::string(1, text_[pos_]) + "'");
    }

    double applyFunction(const std::string& name, double x) {
        double result = 0;
        if (name == "sqrt") {
            if (x < 0) fail("sqrt of a negative number");
            result = std::sqrt(x);
        } else if (name == "log") {
            if (x <= 0) fail("log of zero or a negative number");
            result = std::log10(x);
        } else if (name == "ln") {
            if (x <= 0) fail("ln of zero or a negative number");
            result = std::log(x);
        } else if (name == "exp") {
            result = std::exp(x);
        } else if (name == "sin") {
            result = std::sin(x);
        } else if (name == "cos") {
            result = std::cos(x);
        } else if (name == "tan") {
            result = std::tan(x);
        } else if (name == "abs") {
            result = std::fabs(x);
        } else if (name == "deg") {
            result = x * 3.141592653589793 / 180.0;
        } else {
            fail("unknown function '" + name + "'");
        }
        if (!std::isfinite(result)) fail(name + " result is not a finite number");
        return result;
    }
};

struct Calculation {
    std::string expression;
    double result;
};

std::vector<Calculation> history;

void evaluate() {
    std::string expression = readLine("Enter expression: ");
    if (expression.empty()) {
        std::cout << "Expression cannot be empty.\n";
        return;
    }
    try {
        Parser parser(expression);
        double result = parser.parse();
        std::cout << "Result: " << result << "\n";
        history.push_back({expression, result});
    } catch (const std::exception& error) {
        std::cout << "Error: " << error.what() << ".\n";
    }
}

void viewHistory() {
    if (history.empty()) {
        std::cout << "No history available.\n";
        return;
    }
    std::cout << "\nCalculation History:\n";
    for (const Calculation& entry : history) {
        std::cout << entry.expression << " = " << entry.result << "\n";
    }
}

int main() {
    std::cout << "Scientific Calculator\nSupports + - * / % ^ parentheses, pi, e, and sqrt log ln exp sin cos tan abs deg.\n";
    std::cout << "Trigonometry uses radians. Use deg(90) to convert degrees to radians, for example sin(deg(90)).\n";
    try {
        while (true) {
            std::cout << "\n1. Evaluate Expression\n2. View History\n3. Exit\n";
            long long choice = readInteger("Enter choice: ", 1, 3);
            if (choice == 1) evaluate();
            else if (choice == 2) viewHistory();
            else return 0;
        }
    } catch (const InputClosed&) {
        std::cout << "\nInput closed. Exiting.\n";
        return 0;
    }
}
