// #14
"use strict";
(function () {
  var cpdProjects = [
    {
      rank: 1,
      name: "Student Attendance System",
      level: "Basic",
      tier: 1,
      status: "complete",
      code: "P1-Student-Attendance-System.cpp",
      demo: "",
      description: "Student records with duplicate roll checks, full names, present and total days, attendance percentage, and file persistence.",
      tags: ["structs", "vectors", "file persistence"]
    },
    {
      rank: 2,
      name: "Railway Ticket Reservation System",
      level: "Basic",
      tier: 1,
      status: "complete",
      code: "P2-Railway-Ticket-Reservation-System.cpp",
      demo: "",
      description: "Train ticket booking and cancellation with date validation, fares in paise, multi-word stations, and persistence across restarts.",
      tags: ["booking", "date validation", "persistence"]
    },
    {
      rank: 3,
      name: "Expense Tracker",
      level: "Basic",
      tier: 1,
      status: "complete",
      code: "P3-Expense-Tracker.cpp",
      demo: "expense-tracker.html",
      description: "Expenses with category and monthly reports, maps, money in paise, delete, and persistence.",
      tags: ["maps", "reports", "money math"]
    },
    {
      rank: 4,
      name: "Quiz Game",
      level: "Intermediate",
      tier: 2,
      status: "complete",
      code: "P4-Quiz-Game.cpp",
      demo: "quiz-game.html",
      description: "Ten seeded C++ questions, shuffled no-repeat rounds of five, validated answers, and a sorted persistent scoreboard.",
      tags: ["shuffle", "scoreboard", "validation"]
    },
    {
      rank: 5,
      name: "File Encryption",
      level: "Intermediate",
      tier: 2,
      status: "complete",
      code: "P5-File-Encryption.cpp",
      demo: "",
      description: "XOR keystream file encryption with an integrity checksum that detects wrong keys and tampering. A learning exercise, not secure encryption.",
      tags: ["XOR keystream", "checksum", "binary files"]
    },
    {
      rank: 6,
      name: "Scientific Calculator",
      level: "Advanced",
      tier: 4,
      status: "complete",
      code: "P6-Scientific-Calculator.cpp",
      demo: "scientific-calculator.html",
      description: "Recursive descent expression parser with precedence, parentheses, power, modulo, functions, constants, history, and specific domain errors.",
      tags: ["parser", "precedence", "functions"]
    },
    {
      rank: 7,
      name: "Grade Predictor",
      level: "Advanced",
      tier: 4,
      status: "complete",
      code: "P7-Grade-Predictor.cpp",
      demo: "grade-predictor.html",
      description: "Linear regression by gradient descent on a synthetic dataset, feature normalization, clamped predictions, and MAE and R2 training metrics.",
      tags: ["gradient descent", "regression", "normalization"]
    },
    {
      rank: 8,
      name: "Ray Tracer",
      level: "Advanced+",
      tier: 5,
      status: "complete",
      code: "P8-Ray-Tracer.cpp",
      demo: "ray-tracer.html",
      description: "Recursive ray tracer with diffuse, metal, and glass materials, shadows, Schlick fresnel refraction, antialiasing, deterministic sampling, and multithreaded PPM rendering.",
      tags: ["ray tracing", "materials", "multithreading"]
    },
    {
      rank: 9,
      name: "Tensor Autograd Engine",
      level: "Expert",
      tier: 6,
      status: "complete",
      code: "P9-Tensor-Autograd-Engine.cpp",
      demo: "tensor-autograd.html",
      description: "Tensor library with broadcasting and reverse-mode automatic differentiation, SGD and Adam optimizers, and MLPs trained on XOR and a two-class spiral, verified by finite-difference gradient checks.",
      tags: ["autograd", "tensors", "neural networks"]
    },
    {
      rank: 10,
      name: "Raft Consensus Simulator",
      level: "Expert+",
      tier: 7,
      status: "complete",
      code: "P10-Raft-Consensus-Simulator.cpp",
      demo: "raft-consensus.html",
      description: "Discrete-event Raft simulation with leader election, log replication, majority commit, partitions, crash recovery, and safety invariant checking after every event.",
      tags: ["consensus", "distributed systems", "simulation"]
    }
  ];
  var cpdData = {
    projects: cpdProjects,
    levels: ["Basic", "Intermediate", "Intermediate+", "Advanced", "Advanced+", "Expert", "Expert+"],
    codeBaseUrl: "https://github.com/princeshahgithub/Cpp-Projects/blob/main/"
  };
  if (typeof window !== "undefined") {
    window.cppProjectsData = cpdData;
  }
  if (typeof module !== "undefined" && module.exports) {
    module.exports = cpdData;
  }
})();
