// #3
#include <algorithm>
#include <cctype>
#include <cmath>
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

long long readMoneyPaise(const std::string& prompt) {
    while (true) {
        std::string value = readLine(prompt);
        try {
            std::size_t used = 0;
            double rupees = std::stod(value, &used);
            if (used == value.size() && std::isfinite(rupees) && rupees > 0 && rupees <= 1000000) {
                return static_cast<long long>(std::llround(rupees * 100.0));
            }
        } catch (...) {
        }
        std::cout << "Please enter a fare above Rs 0, for example 450.50.\n";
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

struct Ticket {
    std::string passenger;
    long long train = 0;
    long long seat = 0;
    std::string departure;
    std::string destination;
    std::string date;
    long long farePaise = 0;
};

std::vector<Ticket> tickets;
long long seatCounter = 1;
const std::string dataFile = "tickets.txt";

void saveTickets() {
    std::ofstream file(dataFile);
    if (!file) {
        std::cout << "Warning: could not save tickets.\n";
        return;
    }
    for (const Ticket& t : tickets) {
        file << t.passenger << '|' << t.train << '|' << t.seat << '|' << t.departure << '|'
             << t.destination << '|' << t.date << '|' << t.farePaise << '\n';
    }
}

void loadTickets() {
    std::ifstream file(dataFile);
    if (!file) return;
    std::string line;
    while (std::getline(file, line)) {
        std::stringstream stream(line);
        Ticket t;
        std::string train;
        std::string seat;
        std::string fare;
        if (!std::getline(stream, t.passenger, '|')) continue;
        if (!std::getline(stream, train, '|')) continue;
        if (!std::getline(stream, seat, '|')) continue;
        if (!std::getline(stream, t.departure, '|')) continue;
        if (!std::getline(stream, t.destination, '|')) continue;
        if (!std::getline(stream, t.date, '|')) continue;
        if (!std::getline(stream, fare)) continue;
        try {
            t.train = std::stoll(train);
            t.seat = std::stoll(seat);
            t.farePaise = std::stoll(fare);
        } catch (...) {
            continue;
        }
        if (!t.passenger.empty() && t.train > 0 && t.seat > 0 && validDate(t.date) && t.farePaise > 0) {
            tickets.push_back(t);
            seatCounter = std::max(seatCounter, t.seat + 1);
        }
    }
}

void bookTicket() {
    Ticket t;
    t.passenger = readText("Enter Passenger Name: ");
    t.train = readInteger("Enter Train Number: ", 1, 99999);
    t.departure = readText("Enter Departure Station: ");
    t.destination = readText("Enter Destination Station: ");
    if (t.departure == t.destination) {
        std::cout << "Departure and destination cannot be the same. Ticket not booked.\n";
        return;
    }
    t.date = readDate("Enter Journey Date (YYYY-MM-DD): ");
    t.farePaise = readMoneyPaise("Enter Fare (Rs): ");
    t.seat = seatCounter++;
    tickets.push_back(t);
    saveTickets();
    std::cout << "Ticket booked successfully. Seat Number: " << t.seat << " | Fare: " << money(t.farePaise) << "\n";
}

void displayTickets() {
    if (tickets.empty()) {
        std::cout << "No tickets booked yet.\n";
        return;
    }
    std::cout << "\nBooked Tickets:\n";
    long long total = 0;
    for (const Ticket& t : tickets) {
        total += t.farePaise;
        std::cout << "Seat " << t.seat << " | " << t.passenger << " | Train " << t.train
                  << " | " << t.departure << " to " << t.destination << " | " << t.date
                  << " | " << money(t.farePaise) << "\n";
    }
    std::cout << "Total fare collected: " << money(total) << "\n";
}

void cancelTicket() {
    long long seat = readInteger("Enter Seat Number to Cancel: ", 1, 999999999);
    for (auto it = tickets.begin(); it != tickets.end(); ++it) {
        if (it->seat == seat) {
            tickets.erase(it);
            saveTickets();
            std::cout << "Ticket with Seat Number " << seat << " cancelled successfully.\n";
            return;
        }
    }
    std::cout << "Ticket not found.\n";
}

int main() {
    loadTickets();
    try {
        while (true) {
            std::cout << "\nRailway Ticket Reservation System\n1. Book Ticket\n2. Display Tickets\n3. Cancel Ticket\n4. Exit\n";
            long long choice = readInteger("Enter choice: ", 1, 4);
            if (choice == 1) bookTicket();
            else if (choice == 2) displayTickets();
            else if (choice == 3) cancelTicket();
            else return 0;
        }
    } catch (const InputClosed&) {
        std::cout << "\nInput closed. Exiting.\n";
        return 0;
    }
}
