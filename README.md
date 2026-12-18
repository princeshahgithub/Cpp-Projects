# Cpp-Projects

Ten C++ projects from basic to expert, built step by step. Progress: 9 of 10 projects complete, P10 upcoming.

Live showcase with a Three.js ranking visualization, React search and filters, and playable demos: https://princeshahgithub.github.io/Cpp-Projects/

Each project is a single self-contained C++17 source file using the standard library only. No external dependencies.

## Projects

| # | Project | Level | Demo | Concepts |
| --- | --- | --- | --- | --- |
| P1 | [Student Attendance System](P1-Student-Attendance-System.cpp) | Basic | - | structs, vectors, file persistence, attendance percentage |
| P2 | [Railway Ticket Reservation System](P2-Railway-Ticket-Reservation-System.cpp) | Basic | - | booking and cancellation, date validation, fare in paise, persistence |
| P3 | [Expense Tracker](P3-Expense-Tracker.cpp) | Basic | [demo](https://princeshahgithub.github.io/Cpp-Projects/expense-tracker.html) | category and monthly reports, maps, money in paise, persistence |
| P4 | [Quiz Game](P4-Quiz-Game.cpp) | Intermediate | [demo](https://princeshahgithub.github.io/Cpp-Projects/quiz-game.html) | seeded questions, shuffled no-repeat rounds, sorted persistent scoreboard |
| P5 | [File Encryption](P5-File-Encryption.cpp) | Intermediate | - | XOR keystream, integrity checksum, tamper and wrong-key detection |
| P6 | [Scientific Calculator](P6-Scientific-Calculator.cpp) | Advanced | [demo](https://princeshahgithub.github.io/Cpp-Projects/scientific-calculator.html) | recursive descent expression parser, precedence, functions, history |
| P7 | [Grade Predictor](P7-Grade-Predictor.cpp) | Advanced | [demo](https://princeshahgithub.github.io/Cpp-Projects/grade-predictor.html) | linear regression, gradient descent, normalization, training metrics |
| P8 | [Ray Tracer](P8-Ray-Tracer.cpp) | Advanced+ | [demo](https://princeshahgithub.github.io/Cpp-Projects/ray-tracer.html) | recursive reflection and refraction, shadows, antialiasing, multithreading |
| P9 | [Tensor Autograd Engine](P9-Tensor-Autograd-Engine.cpp) | Expert | [demo](https://princeshahgithub.github.io/Cpp-Projects/tensor-autograd.html) | broadcasting tensors, reverse-mode autograd, Adam, gradient checks |
| P10 | Upcoming | Expert+ | - | to be decided |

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
- P9 is a tensor autograd engine. Example: `g++ -std=c++17 -O2 P9-Tensor-Autograd-Engine.cpp -o autograd` then `./autograd selftest`, `./autograd xor`, `./autograd spiral`, or `./autograd bench`.
- P8 renders a PPM image. Example: `g++ -std=c++17 -O2 -pthread P8-Ray-Tracer.cpp -o ray-tracer` then `./ray-tracer --width 640 --height 360 --samples 32 --depth 8 --scene classic --output render.ppm`. Add `--ascii` for a terminal preview or `--selftest` for the built-in checks. Scenes: classic, sunset, studio.

## Showcase site

The `docs/` folder is a static GitHub Pages site: a Three.js ranking hero (pillars by level, solid for complete, wireframe for upcoming), a React searchable project list driven by the shared `docs/projects-data.js`, and JavaScript demo recreations that mirror the C++ programs. React and Three.js load from pinned CDNs with a static fallback list if a CDN or WebGL is unavailable. Node is used only for validation tooling, since GitHub Pages cannot run a server: run `node tools/validate-site.js` (or `npm run validate`) to check project data, links, versioned assets, and style rules. Bump the `?v=` asset version in every loading HTML file whenever a `docs/*.js` file changes; the validator enforces versioning.

## License

MIT License. See the [LICENSE](LICENSE) file for details.
