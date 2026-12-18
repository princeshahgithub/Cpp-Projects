// #8
#include <algorithm>
#include <cctype>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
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

double readDouble(const std::string& prompt, double low, double high) {
    while (true) {
        std::string value = readLine(prompt);
        try {
            std::size_t used = 0;
            double number = std::stod(value, &used);
            if (used == value.size() && std::isfinite(number) && number >= low && number <= high) return number;
        } catch (...) {
        }
        std::cout << "Please enter a number from " << low << " to " << high << ".\n";
    }
}

struct DataPoint {
    double studyHours;
    double attendance;
    double assignments;
    double grade;
};

std::vector<DataPoint> dataset = {
    {2, 80, 70, 50}, {3, 85, 75, 55}, {4, 90, 80, 60},
    {5, 95, 85, 65}, {6, 98, 90, 70}, {7, 100, 95, 75},
    {8, 100, 98, 80}, {9, 100, 100, 85}, {10, 100, 100, 90},
    {11, 100, 100, 95}
};

double theta0 = 0;
double theta1 = 0;
double theta2 = 0;
double theta3 = 0;
const double learningRate = 0.3;
const int iterations = 20000;
const std::string modelFile = "model.txt";

double normalize(double value, double low, double high) {
    return (value - low) / (high - low);
}

double predictRaw(double hours, double attendance, double assignments) {
    double x1 = normalize(hours, 2, 11);
    double x2 = normalize(attendance, 80, 100);
    double x3 = normalize(assignments, 70, 100);
    double normalized = theta0 + theta1 * x1 + theta2 * x2 + theta3 * x3;
    return normalized * 45.0 + 50.0;
}

double predict(double hours, double attendance, double assignments) {
    return std::max(0.0, std::min(100.0, predictRaw(hours, attendance, assignments)));
}

double computeCost() {
    double cost = 0;
    for (const DataPoint& data : dataset) {
        double error = (predictRaw(data.studyHours, data.attendance, data.assignments) - data.grade) / 45.0;
        cost += error * error;
    }
    return cost / (2.0 * static_cast<double>(dataset.size()));
}

void reportMetrics() {
    double absoluteError = 0;
    double squaredError = 0;
    double meanGrade = 0;
    for (const DataPoint& data : dataset) meanGrade += data.grade;
    meanGrade /= static_cast<double>(dataset.size());
    double totalVariance = 0;
    for (const DataPoint& data : dataset) {
        double error = predict(data.studyHours, data.attendance, data.assignments) - data.grade;
        absoluteError += std::fabs(error);
        squaredError += error * error;
        totalVariance += (data.grade - meanGrade) * (data.grade - meanGrade);
    }
    double mae = absoluteError / static_cast<double>(dataset.size());
    double r2 = totalVariance == 0 ? 0 : 1.0 - squaredError / totalVariance;
    std::cout << std::fixed << std::setprecision(4)
              << "Training cost: " << computeCost() << " | Mean absolute error: " << mae
              << " grade points | R2: " << r2 << "\n";
}

void trainModel() {
    theta0 = 0;
    theta1 = 0;
    theta2 = 0;
    theta3 = 0;
    double m = static_cast<double>(dataset.size());
    for (int iter = 0; iter < iterations; iter++) {
        double sum0 = 0;
        double sum1 = 0;
        double sum2 = 0;
        double sum3 = 0;
        for (const DataPoint& data : dataset) {
            double x1 = normalize(data.studyHours, 2, 11);
            double x2 = normalize(data.attendance, 80, 100);
            double x3 = normalize(data.assignments, 70, 100);
            double y = normalize(data.grade, 50, 95);
            double error = (theta0 + theta1 * x1 + theta2 * x2 + theta3 * x3) - y;
            sum0 += error;
            sum1 += error * x1;
            sum2 += error * x2;
            sum3 += error * x3;
        }
        theta0 -= learningRate * sum0 / m;
        theta1 -= learningRate * sum1 / m;
        theta2 -= learningRate * sum2 / m;
        theta3 -= learningRate * sum3 / m;
    }
    std::cout << "Training complete after " << iterations << " iterations.\n";
    reportMetrics();
}

void saveModel() {
    std::ofstream file(modelFile);
    if (!file) {
        std::cout << "Warning: could not save model.\n";
        return;
    }
    file << std::setprecision(17) << theta0 << ' ' << theta1 << ' ' << theta2 << ' ' << theta3 << '\n';
}

bool loadModel() {
    std::ifstream file(modelFile);
    if (!file) return false;
    double values[4];
    if (!(file >> values[0] >> values[1] >> values[2] >> values[3])) return false;
    for (double value : values) {
        if (!std::isfinite(value) || std::fabs(value) > 100) return false;
    }
    theta0 = values[0];
    theta1 = values[1];
    theta2 = values[2];
    theta3 = values[3];
    return true;
}

void testModel() {
    double hours = readDouble("Enter study hours per day (0 to 24): ", 0, 24);
    double attendance = readDouble("Enter attendance percentage (0 to 100): ", 0, 100);
    double assignments = readDouble("Enter assignment completion percentage (0 to 100): ", 0, 100);
    std::cout << std::fixed << std::setprecision(2)
              << "Predicted Grade: " << predict(hours, attendance, assignments) << "\n";
}

int main() {
    std::cout << "Student Grade Predictor\nLinear regression by gradient descent on a small synthetic dataset.\n";
    if (loadModel()) {
        std::cout << "Model loaded successfully.\n";
        reportMetrics();
    } else {
        std::cout << "No valid saved model found. Training a new one.\n";
        trainModel();
        saveModel();
    }
    try {
        while (true) {
            std::cout << "\n1. Predict Grade\n2. Train Model Again\n3. Save Model\n4. Exit\n";
            long long choice = readInteger("Enter choice: ", 1, 4);
            if (choice == 1) testModel();
            else if (choice == 2) {
                trainModel();
                saveModel();
            } else if (choice == 3) {
                saveModel();
                std::cout << "Model saved.\n";
            } else return 0;
        }
    } catch (const InputClosed&) {
        std::cout << "\nInput closed. Exiting.\n";
        return 0;
    }
}
