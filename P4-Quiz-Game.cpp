// #5
#include <algorithm>
#include <array>
#include <cctype>
#include <chrono>
#include <fstream>
#include <iostream>
#include <random>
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

char readOption(const std::string& prompt) {
    while (true) {
        std::string value = readLine(prompt);
        if (value.size() == 1) {
            char option = static_cast<char>(std::toupper(static_cast<unsigned char>(value[0])));
            if (option >= 'A' && option <= 'D') return option;
        }
        std::cout << "Please enter A, B, C, or D.\n";
    }
}

struct Question {
    std::string text;
    std::array<std::string, 4> options;
    char correct = 'A';
};

struct Player {
    std::string name;
    long long score = 0;
};

std::vector<Question> questions;
std::vector<Player> scoreboard;
const std::string scoreFile = "quiz-scores.txt";

void seedQuestions() {
    questions = {
        {"Which keyword creates a class in C++?", {"class", "struct only", "object", "define"}, 'A'},
        {"Which header is used for input and output streams?", {"vector", "iostream", "string", "cmath"}, 'B'},
        {"What does STL stand for?", {"Standard Template Library", "Simple Type Language", "Static Tool Library", "Standard Text Layout"}, 'A'},
        {"Which container stores key-value pairs sorted by key?", {"vector", "queue", "map", "stack"}, 'C'},
        {"Which operator accesses a member through a pointer?", {"dot", "arrow", "scope", "comma"}, 'B'},
        {"What is the size of a char in C++?", {"1 byte", "2 bytes", "4 bytes", "8 bytes"}, 'A'},
        {"Which keyword prevents a variable from being modified?", {"static", "const", "mutable", "inline"}, 'B'},
        {"Which loop checks its condition after the first iteration?", {"for", "while", "do while", "range for"}, 'C'},
        {"Which function is the entry point of a C++ program?", {"start", "run", "main", "init"}, 'C'},
        {"Which smart pointer expresses unique ownership?", {"shared_ptr", "weak_ptr", "unique_ptr", "auto_ptr"}, 'C'}
    };
}

void saveScores() {
    std::ofstream file(scoreFile);
    if (!file) return;
    for (const Player& p : scoreboard) file << p.name << '|' << p.score << '\n';
}

void loadScores() {
    std::ifstream file(scoreFile);
    if (!file) return;
    std::string line;
    while (std::getline(file, line)) {
        std::stringstream stream(line);
        Player p;
        std::string score;
        if (!std::getline(stream, p.name, '|')) continue;
        if (!std::getline(stream, score)) continue;
        try {
            p.score = std::stoll(score);
        } catch (...) {
            continue;
        }
        if (!p.name.empty() && p.score >= 0) scoreboard.push_back(p);
    }
}

void addQuestion() {
    Question q;
    q.text = readText("Enter question: ");
    for (int i = 0; i < 4; i++) {
        q.options[static_cast<std::size_t>(i)] = readText(std::string("Enter option ") + static_cast<char>('A' + i) + ": ");
    }
    q.correct = readOption("Enter correct option (A, B, C, D): ");
    questions.push_back(q);
    std::cout << "Question added successfully.\n";
}

void removeQuestion() {
    if (questions.empty()) {
        std::cout << "No questions available to remove.\n";
        return;
    }
    long long index = readInteger("Enter question index to remove (1 to " + std::to_string(questions.size()) + "): ",
                                  1, static_cast<long long>(questions.size()));
    questions.erase(questions.begin() + (index - 1));
    std::cout << "Question removed successfully.\n";
}

void displayQuestions() {
    if (questions.empty()) {
        std::cout << "No questions available.\n";
        return;
    }
    std::cout << "\nList of Questions:\n";
    for (std::size_t i = 0; i < questions.size(); i++) {
        std::cout << i + 1 << ". " << questions[i].text << "\n";
    }
}

void displayScoreboard() {
    if (scoreboard.empty()) {
        std::cout << "No scores recorded.\n";
        return;
    }
    std::vector<Player> sorted = scoreboard;
    std::sort(sorted.begin(), sorted.end(), [](const Player& a, const Player& b) { return a.score > b.score; });
    std::cout << "\nScoreboard:\n";
    for (std::size_t i = 0; i < sorted.size(); i++) {
        std::cout << i + 1 << ". " << sorted[i].name << " - " << sorted[i].score << "\n";
    }
}

void playQuiz() {
    if (questions.size() < 5) {
        std::cout << "Not enough questions to start the quiz. Add more questions.\n";
        return;
    }
    std::string playerName = readText("Enter your name: ");
    std::vector<std::size_t> order(questions.size());
    for (std::size_t i = 0; i < order.size(); i++) order[i] = i;
    unsigned seed = static_cast<unsigned>(std::chrono::steady_clock::now().time_since_epoch().count());
    std::mt19937 generator(seed);
    std::shuffle(order.begin(), order.end(), generator);

    long long score = 0;
    for (int round = 0; round < 5; round++) {
        const Question& q = questions[order[static_cast<std::size_t>(round)]];
        std::cout << "\nQuestion " << round + 1 << " of 5: " << q.text << "\n";
        for (int i = 0; i < 4; i++) {
            std::cout << static_cast<char>('A' + i) << ". " << q.options[static_cast<std::size_t>(i)] << "\n";
        }
        char answer = readOption("Your answer: ");
        if (answer == q.correct) {
            std::cout << "Correct.\n";
            score += 10;
        } else {
            std::cout << "Wrong. The correct answer was " << q.correct << ".\n";
        }
    }
    std::cout << "Quiz Over. " << playerName << " scored: " << score << " out of 50\n";
    scoreboard.push_back({playerName, score});
    saveScores();
}

int main() {
    seedQuestions();
    loadScores();
    try {
        while (true) {
            std::cout << "\nQuiz Game\n1. Play Quiz\n2. Add Question\n3. Remove Question\n4. View Questions\n5. View Scoreboard\n6. Exit\n";
            long long choice = readInteger("Enter choice: ", 1, 6);
            if (choice == 1) playQuiz();
            else if (choice == 2) addQuestion();
            else if (choice == 3) removeQuestion();
            else if (choice == 4) displayQuestions();
            else if (choice == 5) displayScoreboard();
            else return 0;
        }
    } catch (const InputClosed&) {
        std::cout << "\nInput closed. Exiting.\n";
        return 0;
    }
}
