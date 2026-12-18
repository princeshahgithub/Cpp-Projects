// #4
#include <cctype>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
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

std::string readText(const std::string& prompt) {
    while (true) {
        std::string value = readLine(prompt);
        if (!value.empty() && value.find('|') == std::string::npos) return value;
        std::cout << "Please enter a non-empty value without the | character.\n";
    }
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

long long readMoneyPaise(const std::string& prompt) {
    while (true) {
        std::string value = readLine(prompt);
        try {
            std::size_t used = 0;
            double rupees = std::stod(value, &used);
            if (used == value.size() && std::isfinite(rupees) && rupees > 0 && rupees <= 100000000) {
                return static_cast<long long>(std::llround(rupees * 100.0));
            }
        } catch (...) {
        }
        std::cout << "Please enter an amount above Rs 0, for example 250.75.\n";
    }
}

bool validDate(const std::string& date) {
    if (date.size() != 10 || date[4] != '-' || date[7] != '-') return false;
    for (std::size_t i = 0; i < date.size(); i++) {
        if (i != 4 && i != 7 && !std::isdigit(static_cast<unsigned char>(date[i]))) return false;
    }
    int year = std::stoi(date.substr(0, 4));
    int month = std::stoi(date.substr(5, 2));
    int day = std::stoi(date.substr(8, 2));
    if (year < 2000 || year > 2100 || month < 1 || month > 12 || day < 1) return false;
    const int daysInMonth[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    int limit = daysInMonth[month - 1];
    if (month == 2 && ((year % 4 == 0 && year % 100 != 0) || year % 400 == 0)) limit = 29;
    return day <= limit;
}

std::string readDate(const std::string& prompt) {
    while (true) {
        std::string date = readLine(prompt);
        if (validDate(date)) return date;
        std::cout << "Please enter a valid date as YYYY-MM-DD.\n";
    }
}

std::string money(long long paise) {
    std::ostringstream out;
    out << "Rs " << paise / 100 << '.' << std::setw(2) << std::setfill('0') << paise % 100;
    return out.str();
}

struct Expense {
    std::string category;
    long long amountPaise = 0;
    std::string date;
};

std::vector<Expense> expenses;
const std::string dataFile = "expenses.txt";

void saveExpenses() {
    std::ofstream file(dataFile);
    if (!file) {
        std::cout << "Warning: could not save expenses.\n";
        return;
    }
    for (const Expense& e : expenses) {
        file << e.category << '|' << e.amountPaise << '|' << e.date << '\n';
    }
}

void loadExpenses() {
    std::ifstream file(dataFile);
    if (!file) return;
    std::string line;
    while (std::getline(file, line)) {
        std::stringstream stream(line);
        Expense e;
        std::string amount;
        if (!std::getline(stream, e.category, '|')) continue;
        if (!std::getline(stream, amount, '|')) continue;
        if (!std::getline(stream, e.date)) continue;
        try {
            e.amountPaise = std::stoll(amount);
        } catch (...) {
            continue;
        }
        if (!e.category.empty() && e.amountPaise > 0 && validDate(e.date)) expenses.push_back(e);
    }
}

void addExpense() {
    Expense e;
    e.category = readText("Enter Expense Category: ");
    e.amountPaise = readMoneyPaise("Enter Amount (Rs): ");
    e.date = readDate("Enter Date (YYYY-MM-DD): ");
    expenses.push_back(e);
    saveExpenses();
    std::cout << "Expense added successfully.\n";
}

void displayExpenses() {
    if (expenses.empty()) {
        std::cout << "No expenses recorded.\n";
        return;
    }
    std::cout << "\nRecorded Expenses:\n";
    for (std::size_t i = 0; i < expenses.size(); i++) {
        const Expense& e = expenses[i];
        std::cout << i + 1 << ". " << e.category << " | " << money(e.amountPaise) << " | " << e.date << "\n";
    }
}

void deleteExpense() {
    if (expenses.empty()) {
        std::cout << "No expenses recorded.\n";
        return;
    }
    displayExpenses();
    long long index = readInteger("Enter expense number to delete: ", 1, static_cast<long long>(expenses.size()));
    expenses.erase(expenses.begin() + (index - 1));
    saveExpenses();
    std::cout << "Expense deleted successfully.\n";
}

void generateReport() {
    if (expenses.empty()) {
        std::cout << "No expenses recorded to generate a report.\n";
        return;
    }
    long long total = 0;
    std::map<std::string, long long> byCategory;
    std::map<std::string, long long> byMonth;
    for (const Expense& e : expenses) {
        total += e.amountPaise;
        byCategory[e.category] += e.amountPaise;
        byMonth[e.date.substr(0, 7)] += e.amountPaise;
    }
    std::cout << "\nFinancial Report:\n";
    std::cout << "Total Expenses: " << money(total) << " across " << expenses.size() << " entries\n";
    std::cout << "By category:\n";
    for (const auto& entry : byCategory) std::cout << "  " << entry.first << ": " << money(entry.second) << "\n";
    std::cout << "By month:\n";
    for (const auto& entry : byMonth) std::cout << "  " << entry.first << ": " << money(entry.second) << "\n";
}

int main() {
    loadExpenses();
    try {
        while (true) {
            std::cout << "\nExpense Tracker\n1. Add Expense\n2. Display Expenses\n3. Delete Expense\n4. Generate Report\n5. Exit\n";
            long long choice = readInteger("Enter choice: ", 1, 5);
            if (choice == 1) addExpense();
            else if (choice == 2) displayExpenses();
            else if (choice == 3) deleteExpense();
            else if (choice == 4) generateReport();
            else return 0;
        }
    } catch (const InputClosed&) {
        std::cout << "\nInput closed. Exiting.\n";
        return 0;
    }
}
