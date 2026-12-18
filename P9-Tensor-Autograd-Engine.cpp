// #10
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <functional>
#include <iomanip>
#include <iostream>
#include <memory>
#include <numeric>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace {

int numelOf(const std::vector<int>& shape) {
    int n = 1;
    for (int d : shape) {
        if (d <= 0) throw std::invalid_argument("shape dimensions must be positive");
        n *= d;
    }
    return shape.empty() ? 1 : n;
}

std::vector<int> stridesOf(const std::vector<int>& shape) {
    std::vector<int> s(shape.size(), 1);
    for (int i = static_cast<int>(shape.size()) - 2; i >= 0; --i) {
        s[static_cast<std::size_t>(i)] = s[static_cast<std::size_t>(i + 1)] * shape[static_cast<std::size_t>(i + 1)];
    }
    return s;
}

std::vector<int> broadcastShape(const std::vector<int>& a, const std::vector<int>& b) {
    std::size_t n = std::max(a.size(), b.size());
    std::vector<int> out(n, 1);
    for (std::size_t i = 0; i < n; ++i) {
        int da = i + a.size() >= n ? a[i + a.size() - n] : 1;
        int db = i + b.size() >= n ? b[i + b.size() - n] : 1;
        if (da != db && da != 1 && db != 1) throw std::invalid_argument("shapes are not broadcastable");
        out[i] = std::max(da, db);
    }
    return out;
}

int broadcastIndex(int flat, const std::vector<int>& outShape, const std::vector<int>& inShape) {
    if (inShape.empty()) return 0;
    std::vector<int> outStrides = stridesOf(outShape);
    std::vector<int> inStrides = stridesOf(inShape);
    std::size_t offset = outShape.size() - inShape.size();
    int idx = 0;
    int rem = flat;
    for (std::size_t i = 0; i < outShape.size(); ++i) {
        int coord = rem / outStrides[i];
        rem %= outStrides[i];
        if (i >= offset) {
            std::size_t j = i - offset;
            if (inShape[j] != 1) idx += coord * inStrides[j];
        }
    }
    return idx;
}

std::vector<double> reduceGrad(const std::vector<double>& grad, const std::vector<int>& outShape,
                               const std::vector<int>& inShape) {
    std::vector<double> reduced(static_cast<std::size_t>(numelOf(inShape)), 0.0);
    for (std::size_t i = 0; i < grad.size(); ++i) {
        reduced[static_cast<std::size_t>(broadcastIndex(static_cast<int>(i), outShape, inShape))] += grad[i];
    }
    return reduced;
}

struct Impl {
    std::vector<int> shape;
    std::vector<double> data;
    std::vector<double> grad;
    std::vector<std::shared_ptr<Impl>> parents;
    std::function<void(const std::vector<double>&)> backwardFn;
    bool requiresGrad = false;
};

class Tensor {
public:
    std::shared_ptr<Impl> impl;

    Tensor() = default;
    explicit Tensor(std::shared_ptr<Impl> p) : impl(std::move(p)) {}

    static Tensor make(std::vector<int> shape, std::vector<double> data, bool requiresGrad = false) {
        if (static_cast<int>(data.size()) != numelOf(shape)) throw std::invalid_argument("data size does not match shape");
        auto p = std::make_shared<Impl>();
        p->shape = std::move(shape);
        p->data = std::move(data);
        p->grad.assign(p->data.size(), 0.0);
        p->requiresGrad = requiresGrad;
        return Tensor(p);
    }
    static Tensor scalar(double v, bool requiresGrad = false) { return make({}, {v}, requiresGrad); }
    static Tensor zeros(std::vector<int> shape, bool requiresGrad = false) {
        return make(shape, std::vector<double>(static_cast<std::size_t>(numelOf(shape)), 0.0), requiresGrad);
    }
    static Tensor ones(std::vector<int> shape, bool requiresGrad = false) {
        return make(shape, std::vector<double>(static_cast<std::size_t>(numelOf(shape)), 1.0), requiresGrad);
    }

    const std::vector<int>& shape() const { return impl->shape; }
    const std::vector<double>& data() const { return impl->data; }
    const std::vector<double>& grad() const { return impl->grad; }
    double item() const {
        if (impl->data.size() != 1) throw std::invalid_argument("item requires a single element tensor");
        return impl->data[0];
    }
    void zeroGrad() const { std::fill(impl->grad.begin(), impl->grad.end(), 0.0); }

    void backward() const {
        std::vector<std::shared_ptr<Impl>> topo;
        std::set<const Impl*> seen;
        std::function<void(const std::shared_ptr<Impl>&)> visit = [&](const std::shared_ptr<Impl>& node) {
            if (!seen.insert(node.get()).second) return;
            for (const auto& parent : node->parents) visit(parent);
            topo.push_back(node);
        };
        visit(impl);
        std::fill(impl->grad.begin(), impl->grad.end(), 1.0);
        for (auto it = topo.rbegin(); it != topo.rend(); ++it) {
            if ((*it)->backwardFn) (*it)->backwardFn((*it)->grad);
        }
    }
};

Tensor node(std::vector<int> shape, std::vector<double> data, std::vector<Tensor> parents,
            std::function<void(const std::vector<double>&)> fn) {
    Tensor out = Tensor::make(std::move(shape), std::move(data), true);
    for (const Tensor& p : parents) out.impl->parents.push_back(p.impl);
    out.impl->backwardFn = std::move(fn);
    return out;
}

void accumulate(const std::shared_ptr<Impl>& target, const std::vector<double>& delta) {
    for (std::size_t i = 0; i < delta.size(); ++i) target->grad[i] += delta[i];
}

Tensor binaryOp(const Tensor& a, const Tensor& b, int kind) {
    std::vector<int> shape = broadcastShape(a.shape(), b.shape());
    int n = numelOf(shape);
    std::vector<double> out(static_cast<std::size_t>(n));
    for (int i = 0; i < n; ++i) {
        double x = a.data()[static_cast<std::size_t>(broadcastIndex(i, shape, a.shape()))];
        double y = b.data()[static_cast<std::size_t>(broadcastIndex(i, shape, b.shape()))];
        if (kind == 0) out[static_cast<std::size_t>(i)] = x + y;
        else if (kind == 1) out[static_cast<std::size_t>(i)] = x - y;
        else if (kind == 2) out[static_cast<std::size_t>(i)] = x * y;
        else {
            if (y == 0.0) throw std::invalid_argument("division by zero in tensor op");
            out[static_cast<std::size_t>(i)] = x / y;
        }
    }
    auto ai = a.impl;
    auto bi = b.impl;
    std::vector<int> aShape = a.shape();
    std::vector<int> bShape = b.shape();
    std::vector<double> aData = a.data();
    std::vector<double> bData = b.data();
    return node(shape, out, {a, b}, [ai, bi, shape, aShape, bShape, aData, bData, kind](const std::vector<double>& g) {
        std::vector<double> ga(g.size()), gb(g.size());
        for (std::size_t i = 0; i < g.size(); ++i) {
            double x = aData[static_cast<std::size_t>(broadcastIndex(static_cast<int>(i), shape, aShape))];
            double y = bData[static_cast<std::size_t>(broadcastIndex(static_cast<int>(i), shape, bShape))];
            if (kind == 0) { ga[i] = g[i]; gb[i] = g[i]; }
            else if (kind == 1) { ga[i] = g[i]; gb[i] = -g[i]; }
            else if (kind == 2) { ga[i] = g[i] * y; gb[i] = g[i] * x; }
            else { ga[i] = g[i] / y; gb[i] = -g[i] * x / (y * y); }
        }
        accumulate(ai, reduceGrad(ga, shape, aShape));
        accumulate(bi, reduceGrad(gb, shape, bShape));
    });
}

Tensor add(const Tensor& a, const Tensor& b) { return binaryOp(a, b, 0); }
Tensor sub(const Tensor& a, const Tensor& b) { return binaryOp(a, b, 1); }
Tensor mul(const Tensor& a, const Tensor& b) { return binaryOp(a, b, 2); }
Tensor divOp(const Tensor& a, const Tensor& b) { return binaryOp(a, b, 3); }

Tensor unaryOp(const Tensor& a, int kind, double param = 0.0) {
    std::vector<double> out(a.data().size());
    for (std::size_t i = 0; i < out.size(); ++i) {
        double x = a.data()[i];
        if (kind == 0) out[i] = std::max(0.0, x);
        else if (kind == 1) out[i] = 1.0 / (1.0 + std::exp(-x));
        else if (kind == 2) out[i] = std::tanh(x);
        else if (kind == 3) out[i] = std::exp(x);
        else if (kind == 4) {
            if (x <= 0.0) throw std::invalid_argument("log of non-positive value in tensor op");
            out[i] = std::log(x);
        } else if (kind == 5) out[i] = std::pow(x, param);
        else out[i] = -x;
    }
    auto ai = a.impl;
    std::vector<double> aData = a.data();
    std::vector<double> outCopy = out;
    return node(a.shape(), out, {a}, [ai, aData, outCopy, kind, param](const std::vector<double>& g) {
        std::vector<double> ga(g.size());
        for (std::size_t i = 0; i < g.size(); ++i) {
            double x = aData[i];
            double d = 0.0;
            if (kind == 0) d = x > 0.0 ? 1.0 : 0.0;
            else if (kind == 1) d = outCopy[i] * (1.0 - outCopy[i]);
            else if (kind == 2) d = 1.0 - outCopy[i] * outCopy[i];
            else if (kind == 3) d = outCopy[i];
            else if (kind == 4) d = 1.0 / x;
            else if (kind == 5) d = param * std::pow(x, param - 1.0);
            else d = -1.0;
            ga[i] = g[i] * d;
        }
        accumulate(ai, ga);
    });
}

Tensor relu(const Tensor& a) { return unaryOp(a, 0); }
Tensor sigmoid(const Tensor& a) { return unaryOp(a, 1); }
Tensor tanhOp(const Tensor& a) { return unaryOp(a, 2); }
Tensor expOp(const Tensor& a) { return unaryOp(a, 3); }
Tensor logOp(const Tensor& a) { return unaryOp(a, 4); }
Tensor powOp(const Tensor& a, double p) { return unaryOp(a, 5, p); }
Tensor neg(const Tensor& a) { return unaryOp(a, 6); }

Tensor sumAll(const Tensor& a) {
    double total = std::accumulate(a.data().begin(), a.data().end(), 0.0);
    auto ai = a.impl;
    std::size_t n = a.data().size();
    return node({}, {total}, {a}, [ai, n](const std::vector<double>& g) {
        accumulate(ai, std::vector<double>(n, g[0]));
    });
}

Tensor meanAll(const Tensor& a) {
    double scale = 1.0 / static_cast<double>(a.data().size());
    return mul(sumAll(a), Tensor::scalar(scale));
}

Tensor transpose(const Tensor& a) {
    if (a.shape().size() != 2) throw std::invalid_argument("transpose requires a 2D tensor");
    int rows = a.shape()[0];
    int cols = a.shape()[1];
    std::vector<double> out(a.data().size());
    for (int i = 0; i < rows; ++i)
        for (int j = 0; j < cols; ++j)
            out[static_cast<std::size_t>(j * rows + i)] = a.data()[static_cast<std::size_t>(i * cols + j)];
    auto ai = a.impl;
    return node({cols, rows}, out, {a}, [ai, rows, cols](const std::vector<double>& g) {
        std::vector<double> ga(g.size());
        for (int i = 0; i < rows; ++i)
            for (int j = 0; j < cols; ++j)
                ga[static_cast<std::size_t>(i * cols + j)] = g[static_cast<std::size_t>(j * rows + i)];
        accumulate(ai, ga);
    });
}

Tensor reshape(const Tensor& a, std::vector<int> shape) {
    if (numelOf(shape) != static_cast<int>(a.data().size())) throw std::invalid_argument("reshape size mismatch");
    auto ai = a.impl;
    return node(shape, a.data(), {a}, [ai](const std::vector<double>& g) { accumulate(ai, g); });
}

Tensor matmul(const Tensor& a, const Tensor& b) {
    if (a.shape().size() != 2 || b.shape().size() != 2) throw std::invalid_argument("matmul requires 2D tensors");
    int m = a.shape()[0];
    int k = a.shape()[1];
    int n = b.shape()[1];
    if (b.shape()[0] != k) throw std::invalid_argument("matmul inner dimensions do not match");
    std::vector<double> out(static_cast<std::size_t>(m * n), 0.0);
    for (int i = 0; i < m; ++i)
        for (int j = 0; j < n; ++j) {
            double s = 0.0;
            for (int t = 0; t < k; ++t) s += a.data()[static_cast<std::size_t>(i * k + t)] * b.data()[static_cast<std::size_t>(t * n + j)];
            out[static_cast<std::size_t>(i * n + j)] = s;
        }
    auto ai = a.impl;
    auto bi = b.impl;
    std::vector<double> aData = a.data();
    std::vector<double> bData = b.data();
    return node({m, n}, out, {a, b}, [ai, bi, aData, bData, m, k, n](const std::vector<double>& g) {
        std::vector<double> ga(static_cast<std::size_t>(m * k), 0.0);
        std::vector<double> gb(static_cast<std::size_t>(k * n), 0.0);
        for (int i = 0; i < m; ++i)
            for (int t = 0; t < k; ++t) {
                double s = 0.0;
                for (int j = 0; j < n; ++j) s += g[static_cast<std::size_t>(i * n + j)] * bData[static_cast<std::size_t>(t * n + j)];
                ga[static_cast<std::size_t>(i * k + t)] = s;
            }
        for (int t = 0; t < k; ++t)
            for (int j = 0; j < n; ++j) {
                double s = 0.0;
                for (int i = 0; i < m; ++i) s += aData[static_cast<std::size_t>(i * k + t)] * g[static_cast<std::size_t>(i * n + j)];
                gb[static_cast<std::size_t>(t * n + j)] = s;
            }
        accumulate(ai, ga);
        accumulate(bi, gb);
    });
}

struct Rng {
    std::uint64_t state;
    explicit Rng(std::uint64_t seed) : state(seed ? seed : 1) {}
    std::uint64_t next() {
        state += 0x9e3779b97f4a7c15ULL;
        std::uint64_t z = state;
        z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
        z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
        return z ^ (z >> 31);
    }
    double uniform() { return static_cast<double>(next() >> 11) / 9007199254740992.0; }
    double range(double lo, double hi) { return lo + (hi - lo) * uniform(); }
};

struct Sgd {
    double lr;
    double momentum;
    std::vector<std::vector<double>> velocity;
    Sgd(double rate, double mom) : lr(rate), momentum(mom) {}
    void step(const std::vector<Tensor>& params) {
        if (velocity.size() != params.size()) {
            velocity.clear();
            for (const Tensor& p : params) velocity.emplace_back(p.data().size(), 0.0);
        }
        for (std::size_t i = 0; i < params.size(); ++i) {
            for (std::size_t j = 0; j < params[i].data().size(); ++j) {
                velocity[i][j] = momentum * velocity[i][j] - lr * params[i].grad()[j];
                params[i].impl->data[j] += velocity[i][j];
            }
        }
    }
};

struct Adam {
    double lr;
    double beta1 = 0.9;
    double beta2 = 0.999;
    double eps = 1e-8;
    int stepCount = 0;
    std::vector<std::vector<double>> m;
    std::vector<std::vector<double>> v;
    explicit Adam(double rate) : lr(rate) {}
    void step(const std::vector<Tensor>& params) {
        if (m.size() != params.size()) {
            m.clear();
            v.clear();
            for (const Tensor& p : params) {
                m.emplace_back(p.data().size(), 0.0);
                v.emplace_back(p.data().size(), 0.0);
            }
        }
        ++stepCount;
        double bc1 = 1.0 - std::pow(beta1, stepCount);
        double bc2 = 1.0 - std::pow(beta2, stepCount);
        for (std::size_t i = 0; i < params.size(); ++i) {
            for (std::size_t j = 0; j < params[i].data().size(); ++j) {
                double g = params[i].grad()[j];
                m[i][j] = beta1 * m[i][j] + (1.0 - beta1) * g;
                v[i][j] = beta2 * v[i][j] + (1.0 - beta2) * g * g;
                double mHat = m[i][j] / bc1;
                double vHat = v[i][j] / bc2;
                params[i].impl->data[j] -= lr * mHat / (std::sqrt(vHat) + eps);
            }
        }
    }
};

struct Mlp {
    std::vector<Tensor> weights;
    std::vector<Tensor> biases;
    Mlp(const std::vector<int>& sizes, Rng& rng) {
        for (std::size_t i = 0; i + 1 < sizes.size(); ++i) {
            int in = sizes[i];
            int out = sizes[i + 1];
            double limit = std::sqrt(6.0 / static_cast<double>(in + out));
            std::vector<double> w(static_cast<std::size_t>(in * out));
            for (double& x : w) x = rng.range(-limit, limit);
            weights.push_back(Tensor::make({in, out}, w, true));
            biases.push_back(Tensor::zeros({1, out}, true));
        }
    }
    std::vector<Tensor> params() const {
        std::vector<Tensor> p;
        for (std::size_t i = 0; i < weights.size(); ++i) {
            p.push_back(weights[i]);
            p.push_back(biases[i]);
        }
        return p;
    }
    Tensor forward(const Tensor& x) const {
        Tensor h = x;
        for (std::size_t i = 0; i < weights.size(); ++i) {
            h = add(matmul(h, weights[i]), biases[i]);
            if (i + 1 < weights.size()) h = tanhOp(h);
        }
        return h;
    }
};

double gradCheck(const std::function<Tensor(const Tensor&)>& fn, const Tensor& base) {
    Tensor leaf = Tensor::make(base.shape(), base.data(), true);
    Tensor loss = fn(leaf);
    loss.backward();
    std::vector<double> analytic = leaf.grad();
    double maxErr = 0.0;
    const double eps = 1e-6;
    for (std::size_t i = 0; i < base.data().size(); ++i) {
        std::vector<double> plus = base.data();
        std::vector<double> minus = base.data();
        plus[i] += eps;
        minus[i] -= eps;
        double fPlus = fn(Tensor::make(base.shape(), plus, true)).item();
        double fMinus = fn(Tensor::make(base.shape(), minus, true)).item();
        double numeric = (fPlus - fMinus) / (2.0 * eps);
        maxErr = std::max(maxErr, std::abs(numeric - analytic[i]));
    }
    return maxErr;
}

struct Dataset {
    Tensor x;
    Tensor y;
    std::vector<double> xs;
    std::vector<double> ys;
    int n = 0;
};

Dataset xorData() {
    Dataset d;
    d.n = 4;
    d.xs = {0, 0, 0, 1, 1, 0, 1, 1};
    d.ys = {0, 1, 1, 0};
    d.x = Tensor::make({4, 2}, d.xs);
    d.y = Tensor::make({4, 1}, d.ys);
    return d;
}

Dataset spiralData(Rng& rng, int perClass) {
    Dataset d;
    d.n = perClass * 2;
    for (int c = 0; c < 2; ++c) {
        for (int i = 0; i < perClass; ++i) {
            double t = static_cast<double>(i) / static_cast<double>(perClass - 1);
            double r = 0.15 + 0.85 * t;
            double theta = t * 3.141592653589793 * 1.6 + c * 3.141592653589793 + rng.range(-0.06, 0.06);
            d.xs.push_back(r * std::sin(theta));
            d.xs.push_back(r * std::cos(theta));
            d.ys.push_back(static_cast<double>(c));
        }
    }
    d.x = Tensor::make({d.n, 2}, d.xs);
    d.y = Tensor::make({d.n, 1}, d.ys);
    return d;
}

struct TrainResult {
    double firstLoss = 0.0;
    double finalLoss = 0.0;
    double accuracy = 0.0;
};

TrainResult train(Mlp& model, const Dataset& d, int epochs, double lr, bool useAdam, bool verbose) {
    Adam adam(lr);
    Sgd sgd(lr, 0.9);
    TrainResult result;
    for (int epoch = 0; epoch <= epochs; ++epoch) {
        Tensor pred = sigmoid(model.forward(d.x));
        Tensor diff = sub(pred, d.y);
        Tensor loss = meanAll(mul(diff, diff));
        if (epoch == 0) result.firstLoss = loss.item();
        if (epoch == epochs) {
            result.finalLoss = loss.item();
            int correct = 0;
            for (int i = 0; i < d.n; ++i) {
                double label = pred.data()[static_cast<std::size_t>(i)] >= 0.5 ? 1.0 : 0.0;
                if (label == d.ys[static_cast<std::size_t>(i)]) ++correct;
            }
            result.accuracy = static_cast<double>(correct) / static_cast<double>(d.n);
            break;
        }
        if (verbose && epoch % (epochs / 5) == 0) {
            std::cout << "epoch " << epoch << " loss " << std::fixed << std::setprecision(6) << loss.item() << "\n";
        }
        for (const Tensor& p : model.params()) p.zeroGrad();
        loss.backward();
        if (useAdam) adam.step(model.params());
        else sgd.step(model.params());
    }
    return result;
}

void printBoundary(const Mlp& model) {
    std::cout << "decision boundary (0 and 1 are predicted classes):\n";
    for (int row = 0; row < 17; ++row) {
        double y = 1.1 - row * (2.2 / 16.0);
        std::string line;
        for (int col = 0; col < 41; ++col) {
            double x = -1.1 + col * (2.2 / 40.0);
            Tensor input = Tensor::make({1, 2}, {x, y});
            double p = sigmoid(model.forward(input)).item();
            line += p >= 0.5 ? '1' : '0';
        }
        std::cout << line << "\n";
    }
}

bool near(double a, double b, double tol = 1e-9) { return std::abs(a - b) <= tol; }

int selftest() {
    int passed = 0;
    int total = 0;
    auto check = [&](bool ok, const std::string& name) {
        ++total;
        if (ok) ++passed;
        std::cout << (ok ? "PASS " : "FAIL ") << name << "\n";
    };
    Tensor a = Tensor::make({2, 3}, {1, 2, 3, 4, 5, 6}, true);
    Tensor row = Tensor::make({3}, {10, 20, 30}, true);
    Tensor sum = sumAll(add(a, row));
    sum.backward();
    check(near(sum.item(), 141.0), "broadcast add value");
    check(near(row.grad()[0], 2.0) && near(row.grad()[2], 2.0), "broadcast gradient reduces over rows");
    Tensor m1 = Tensor::make({2, 2}, {1, 2, 3, 4}, true);
    Tensor m2 = Tensor::make({2, 2}, {5, 6, 7, 8}, true);
    Tensor prod = matmul(m1, m2);
    check(near(prod.data()[0], 19.0) && near(prod.data()[3], 50.0), "matmul values");
    sumAll(mul(prod, prod)).backward();
    check(near(m1.grad()[0], 2.0 * (19.0 * 5.0 + 22.0 * 6.0)), "matmul gradient left exact");
    check(near(m2.grad()[3], 2.0 * (22.0 * 2.0 + 50.0 * 4.0)), "matmul gradient right exact");
    Tensor shared = Tensor::make({2}, {0.7, -0.4}, true);
    sumAll(add(mul(shared, shared), tanhOp(shared))).backward();
    check(near(shared.grad()[0], 2.0 * 0.7 + 1.0 - std::pow(std::tanh(0.7), 2.0), 1e-12), "shared node gradient accumulates");
    Tensor base = Tensor::make({2, 3}, {0.3, -0.8, 1.2, 0.5, 0.9, -0.2}, true);
    double err1 = gradCheck([](const Tensor& x) {
        return sumAll(tanhOp(add(mul(x, x), sigmoid(x))));
    }, base);
    double err2 = gradCheck([](const Tensor& x) {
        Tensor w = Tensor::make({3, 2}, {0.4, -0.6, 0.9, 0.2, -0.3, 0.8});
        return sumAll(relu(matmul(x, w)));
    }, base);
    Tensor positive = Tensor::make({2, 2}, {0.6, 1.4, 0.9, 2.0}, true);
    double err3 = gradCheck([](const Tensor& x) {
        return sumAll(add(neg(logOp(x)), divOp(expOp(x), add(x, Tensor::scalar(1.0)))));
    }, positive);
    double err4 = gradCheck([](const Tensor& x) {
        return meanAll(powOp(sub(x, Tensor::scalar(0.25)), 3.0));
    }, base);
    double err5 = gradCheck([](const Tensor& x) {
        return sumAll(mul(transpose(x), reshape(x, {3, 2})));
    }, base);
    double maxErr = std::max({err1, err2, err3, err4, err5});
    std::cout << "gradient check max error " << std::scientific << std::setprecision(3) << maxErr << "\n" << std::fixed;
    check(maxErr < 1e-6, "finite difference gradient check all ops below 1e-6");
    bool threw = false;
    try {
        Tensor bad = add(Tensor::make({2, 3}, {1, 2, 3, 4, 5, 6}), Tensor::make({4}, {1, 2, 3, 4}));
        (void)bad;
    } catch (const std::invalid_argument&) {
        threw = true;
    }
    check(threw, "incompatible broadcast shapes rejected");
    Rng rng(42);
    Mlp xorModel({2, 8, 1}, rng);
    TrainResult xr = train(xorModel, xorData(), 2000, 0.05, true, false);
    std::cout << "xor loss " << std::setprecision(6) << xr.firstLoss << " -> " << xr.finalLoss
              << " accuracy " << xr.accuracy * 100.0 << "%\n";
    check(xr.accuracy == 1.0 && xr.finalLoss < 0.01, "xor learned perfectly");
    Rng rng2(7);
    Dataset spiral = spiralData(rng2, 100);
    Mlp spiralModel({2, 16, 16, 1}, rng2);
    TrainResult sr = train(spiralModel, spiral, 3000, 0.01, true, false);
    std::cout << "spiral loss " << sr.firstLoss << " -> " << sr.finalLoss
              << " accuracy " << sr.accuracy * 100.0 << "%\n";
    check(sr.accuracy >= 0.90, "spiral accuracy at least 90 percent");
    std::cout << passed << "/" << total << " selftests passed\n";
    return passed == total ? 0 : 1;
}

}

int main(int argc, char** argv) {
    std::string mode = argc > 1 ? argv[1] : "selftest";
    if (argc > 2 || (mode != "selftest" && mode != "xor" && mode != "spiral" && mode != "bench" && mode != "--help")) {
        std::cerr << "usage: tensor-autograd [selftest|xor|spiral|bench]\n";
        return 2;
    }
    try {
        if (mode == "--help") {
            std::cout << "usage: tensor-autograd [selftest|xor|spiral|bench]\n";
            return 0;
        }
        if (mode == "selftest") return selftest();
        if (mode == "xor") {
            Rng rng(42);
            Mlp model({2, 8, 1}, rng);
            TrainResult r = train(model, xorData(), 2000, 0.05, true, true);
            std::cout << "xor final loss " << std::fixed << std::setprecision(6) << r.finalLoss
                      << " accuracy " << r.accuracy * 100.0 << "%\n";
            return r.accuracy == 1.0 ? 0 : 1;
        }
        if (mode == "spiral") {
            Rng rng(7);
            Dataset d = spiralData(rng, 100);
            Mlp model({2, 16, 16, 1}, rng);
            TrainResult r = train(model, d, 3000, 0.01, true, true);
            std::cout << "spiral final loss " << std::fixed << std::setprecision(6) << r.finalLoss
                      << " accuracy " << r.accuracy * 100.0 << "%\n";
            printBoundary(model);
            return r.accuracy >= 0.90 ? 0 : 1;
        }
        Rng rng(3);
        std::vector<double> av(64 * 64), bv(64 * 64);
        for (double& x : av) x = rng.range(-1.0, 1.0);
        for (double& x : bv) x = rng.range(-1.0, 1.0);
        auto start = std::chrono::steady_clock::now();
        double checksum = 0.0;
        for (int i = 0; i < 50; ++i) {
            Tensor a = Tensor::make({64, 64}, av, true);
            Tensor b = Tensor::make({64, 64}, bv, true);
            Tensor loss = meanAll(tanhOp(matmul(a, b)));
            loss.backward();
            checksum += loss.item() + a.grad()[0];
        }
        auto end = std::chrono::steady_clock::now();
        double ms = std::chrono::duration<double, std::milli>(end - start).count();
        std::cout << "bench 50 matmul 64x64 forward+backward in " << std::fixed << std::setprecision(1) << ms
                  << " ms checksum " << std::setprecision(6) << checksum << "\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "error: " << e.what() << "\n";
        return 1;
    }
}
