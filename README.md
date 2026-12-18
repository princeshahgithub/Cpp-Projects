# Cpp-Projects

Ten C++ projects from basic to advanced, built step by step. Progress: 7 of 10 projects complete, P8 to P10 upcoming.

Each project is a single self-contained C++17 source file using the standard library only. No external dependencies.

## Projects

| # | Project | Level | Concepts |
| --- | --- | --- | --- |
| P1 | [Student Attendance System](P1-Student-Attendance-System.cpp) | Basic | structs, vectors, file persistence, attendance percentage |
| P2 | [Railway Ticket Reservation System](P2-Railway-Ticket-Reservation-System.cpp) | Basic | booking and cancellation, date validation, fare in paise, persistence |
| P3 | [Expense Tracker](P3-Expense-Tracker.cpp) | Basic | category and monthly reports, maps, money in paise, persistence |
| P4 | [Quiz Game](P4-Quiz-Game.cpp) | Intermediate | seeded questions, shuffled no-repeat rounds, sorted persistent scoreboard |
| P5 | [File Encryption](P5-File-Encryption.cpp) | Intermediate | XOR keystream, integrity checksum, tamper and wrong-key detection |
| P6 | [Scientific Calculator](P6-Scientific-Calculator.cpp) | Advanced | recursive descent expression parser, precedence, functions, history |
| P7 | [Grade Predictor](P7-Grade-Predictor.cpp) | Advanced | linear regression, gradient descent, normalization, training metrics |
| P8 | Upcoming | Advanced+ | to be decided |
| P9 | Upcoming | Expert | to be decided |
| P10 | Upcoming | Expert+ | to be decided |

## Build and run

Requires a C++17 compiler such as g++.

```bash
g++ -std=c++17 -Wall -Wextra -Wpedantic P1-Student-Attendance-System.cpp -o attendance
./attendance
```

Replace the file name with any project above. On Windows, the output file gets an .exe extension.

Notes:

- P1, P2, P3, and P4 save data next to the program (attendance.txt, tickets.txt, expenses.txt, quiz-scores.txt) and reload it on the next run.
- P5 encryption is a learning exercise: an XOR keystream with an integrity checksum. It detects wrong keys and tampering, but it is not secure encryption for real secrets.
- P6 trigonometry uses radians. Use deg(90) to convert degrees, for example sin(deg(90)).
- P7 trains on a small synthetic dataset and saves model.txt. Predictions are clamped to 0 to 100.

## License

MIT License. See the [LICENSE](LICENSE) file for details.
