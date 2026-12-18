// #1
#include <algorithm>
#include <cctype>
#include <fstream>
#include <iomanip>
#include <iostream>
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

struct Student {
    std::string name;
    long long roll = 0;
    long long presentDays = 0;
    long long totalDays = 0;
};

std::vector<Student> students;
const std::string dataFile = "attendance.txt";

void saveStudents() {
    std::ofstream file(dataFile);
    if (!file) {
        std::cout << "Warning: could not save attendance data.\n";
        return;
    }
    for (const Student& s : students) {
        file << s.name << '|' << s.roll << '|' << s.presentDays << '|' << s.totalDays << '\n';
    }
}

void loadStudents() {
    std::ifstream file(dataFile);
    if (!file) return;
    std::string line;
    while (std::getline(file, line)) {
        std::stringstream stream(line);
        Student s;
        std::string roll;
        std::string present;
        std::string total;
        if (!std::getline(stream, s.name, '|')) continue;
        if (!std::getline(stream, roll, '|')) continue;
        if (!std::getline(stream, present, '|')) continue;
        if (!std::getline(stream, total)) continue;
        try {
            s.roll = std::stoll(roll);
            s.presentDays = std::stoll(present);
            s.totalDays = std::stoll(total);
        } catch (...) {
            continue;
        }
        if (!s.name.empty() && s.roll > 0 && s.presentDays >= 0 && s.totalDays >= s.presentDays) {
            students.push_back(s);
        }
    }
}

Student* findStudent(long long roll) {
    for (Student& s : students) {
        if (s.roll == roll) return &s;
    }
    return nullptr;
}

void addStudent() {
    Student s;
    s.name = readText("Enter student full name: ");
    s.roll = readInteger("Enter roll number: ", 1, 999999999);
    if (findStudent(s.roll) != nullptr) {
        std::cout << "Roll number " << s.roll << " already exists. Student not added.\n";
        return;
    }
    students.push_back(s);
    saveStudents();
    std::cout << "Student added successfully.\n";
}

void markAttendance() {
    if (students.empty()) {
        std::cout << "No students in the record.\n";
        return;
    }
    long long roll = readInteger("Enter roll number to mark attendance: ", 1, 999999999);
    Student* s = findStudent(roll);
    if (s == nullptr) {
        std::cout << "Student not found.\n";
        return;
    }
    while (true) {
        std::string answer = readLine("Present or absent (P/A): ");
        if (answer.size() == 1 && (answer[0] == 'P' || answer[0] == 'p' || answer[0] == 'A' || answer[0] == 'a')) {
            s->totalDays++;
            if (answer[0] == 'P' || answer[0] == 'p') s->presentDays++;
            saveStudents();
            std::cout << "Attendance marked for " << s->name << " (Roll No: " << s->roll << ").\n";
            return;
        }
        std::cout << "Please enter P or A.\n";
    }
}

void displayAttendance() {
    if (students.empty()) {
        std::cout << "No students in the record.\n";
        return;
    }
    std::vector<Student> sorted = students;
    std::sort(sorted.begin(), sorted.end(), [](const Student& a, const Student& b) { return a.roll < b.roll; });
    std::cout << "\nAttendance Record:\n";
    for (const Student& s : sorted) {
        double percent = s.totalDays == 0 ? 0.0 : 100.0 * static_cast<double>(s.presentDays) / static_cast<double>(s.totalDays);
        std::cout << "Name: " << s.name << " | Roll No: " << s.roll
                  << " | Present: " << s.presentDays << "/" << s.totalDays
                  << " | Attendance: " << std::fixed << std::setprecision(1) << percent << "%\n";
    }
}

int main() {
    loadStudents();
    try {
        while (true) {
            std::cout << "\nStudent Attendance System\n1. Add Student\n2. Mark Attendance\n3. Display Attendance\n4. Exit\n";
            long long choice = readInteger("Enter choice: ", 1, 4);
            if (choice == 1) addStudent();
            else if (choice == 2) markAttendance();
            else if (choice == 3) displayAttendance();
            else return 0;
        }
    } catch (const InputClosed&) {
        std::cout << "\nInput closed. Exiting.\n";
        return 0;
    }
}
