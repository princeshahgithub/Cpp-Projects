// #9
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <limits>
#include <string>
#include <thread>
#include <vector>

namespace {

const double kPi = 3.14159265358979323846;
const double kEpsilon = 0.001;

double clampValue(double value, double low, double high) {
    return std::max(low, std::min(high, value));
}

struct Vec3 {
    double x;
    double y;
    double z;
    Vec3() : x(0.0), y(0.0), z(0.0) {}
    Vec3(double xValue, double yValue, double zValue) : x(xValue), y(yValue), z(zValue) {}
    Vec3 operator-() const { return Vec3(-x, -y, -z); }
    Vec3 operator+(const Vec3& other) const { return Vec3(x + other.x, y + other.y, z + other.z); }
    Vec3 operator-(const Vec3& other) const { return Vec3(x - other.x, y - other.y, z - other.z); }
    Vec3 operator*(double scale) const { return Vec3(x * scale, y * scale, z * scale); }
    Vec3 operator/(double scale) const { return Vec3(x / scale, y / scale, z / scale); }
    Vec3 operator*(const Vec3& other) const { return Vec3(x * other.x, y * other.y, z * other.z); }
    Vec3& operator+=(const Vec3& other) {
        x += other.x;
        y += other.y;
        z += other.z;
        return *this;
    }
    double lengthSquared() const { return x * x + y * y + z * z; }
    double length() const { return std::sqrt(lengthSquared()); }
    bool nearZero() const {
        return std::fabs(x) < 1e-8 && std::fabs(y) < 1e-8 && std::fabs(z) < 1e-8;
    }
};

Vec3 operator*(double scale, const Vec3& value) { return value * scale; }
double dot(const Vec3& a, const Vec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
Vec3 cross(const Vec3& a, const Vec3& b) {
    return Vec3(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x);
}
Vec3 unitVector(const Vec3& value) { return value / value.length(); }
Vec3 reflect(const Vec3& direction, const Vec3& normal) {
    return direction - 2.0 * dot(direction, normal) * normal;
}
Vec3 refract(const Vec3& direction, const Vec3& normal, double ratio) {
    double cosTheta = std::min(dot(-direction, normal), 1.0);
    Vec3 perpendicular = ratio * (direction + cosTheta * normal);
    Vec3 parallel = -std::sqrt(std::fabs(1.0 - perpendicular.lengthSquared())) * normal;
    return perpendicular + parallel;
}
double schlick(double cosine, double ratio) {
    double r0 = (1.0 - ratio) / (1.0 + ratio);
    r0 = r0 * r0;
    return r0 + (1.0 - r0) * std::pow(1.0 - cosine, 5.0);
}

struct Rng {
    std::uint64_t state;
    explicit Rng(std::uint64_t seed) : state(seed == 0 ? 0x9e3779b97f4a7c15ULL : seed) {}
    std::uint64_t nextBits() {
        state += 0x9e3779b97f4a7c15ULL;
        std::uint64_t z = state;
        z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
        z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
        return z ^ (z >> 31);
    }
    double nextDouble() {
        return static_cast<double>(nextBits() >> 11) * (1.0 / 9007199254740992.0);
    }
    Vec3 randomUnitVector() {
        double z = 2.0 * nextDouble() - 1.0;
        double angle = 2.0 * kPi * nextDouble();
        double radius = std::sqrt(std::max(0.0, 1.0 - z * z));
        return Vec3(radius * std::cos(angle), radius * std::sin(angle), z);
    }
    Vec3 randomInUnitSphere() {
        while (true) {
            Vec3 point(2.0 * nextDouble() - 1.0, 2.0 * nextDouble() - 1.0, 2.0 * nextDouble() - 1.0);
            if (point.lengthSquared() < 1.0) {
                return point;
            }
        }
    }
};

struct Ray {
    Vec3 origin;
    Vec3 direction;
    Ray() {}
    Ray(const Vec3& originValue, const Vec3& directionValue)
        : origin(originValue), direction(directionValue) {}
    Vec3 at(double t) const { return origin + t * direction; }
};

enum class MaterialType { Diffuse, Metal, Glass };

struct Material {
    MaterialType type;
    Vec3 albedo;
    double fuzz;
    double indexOfRefraction;
    Material() : type(MaterialType::Diffuse), albedo(0.8, 0.8, 0.8), fuzz(0.0), indexOfRefraction(1.5) {}
    Material(MaterialType typeValue, const Vec3& albedoValue, double fuzzValue, double iorValue)
        : type(typeValue), albedo(albedoValue), fuzz(fuzzValue), indexOfRefraction(iorValue) {}
};

struct HitRecord {
    Vec3 point;
    Vec3 normal;
    double t;
    bool frontFace;
    Material material;
    HitRecord() : t(0.0), frontFace(true) {}
    void setFaceNormal(const Ray& ray, const Vec3& outwardNormal) {
        frontFace = dot(ray.direction, outwardNormal) < 0.0;
        normal = frontFace ? outwardNormal : -outwardNormal;
    }
};

struct Sphere {
    Vec3 center;
    double radius;
    Material material;
    Sphere(const Vec3& centerValue, double radiusValue, const Material& materialValue)
        : center(centerValue), radius(radiusValue), material(materialValue) {}
    bool hit(const Ray& ray, double tMin, double tMax, HitRecord& record) const {
        Vec3 oc = ray.origin - center;
        double a = ray.direction.lengthSquared();
        double halfB = dot(oc, ray.direction);
        double c = oc.lengthSquared() - radius * radius;
        double discriminant = halfB * halfB - a * c;
        if (discriminant < 0.0) {
            return false;
        }
        double sqrtDiscriminant = std::sqrt(discriminant);
        double root = (-halfB - sqrtDiscriminant) / a;
        if (root < tMin || root > tMax) {
            root = (-halfB + sqrtDiscriminant) / a;
            if (root < tMin || root > tMax) {
                return false;
            }
        }
        record.t = root;
        record.point = ray.at(root);
        Vec3 outwardNormal = (record.point - center) / radius;
        record.setFaceNormal(ray, outwardNormal);
        record.material = material;
        return true;
    }
};

struct Plane {
    double y;
    Vec3 colorA;
    Vec3 colorB;
    double checkerSize;
    Plane(double yValue, const Vec3& a, const Vec3& b, double size)
        : y(yValue), colorA(a), colorB(b), checkerSize(size) {}
    bool hit(const Ray& ray, double tMin, double tMax, HitRecord& record) const {
        if (std::fabs(ray.direction.y) < 1e-9) {
            return false;
        }
        double t = (y - ray.origin.y) / ray.direction.y;
        if (t < tMin || t > tMax) {
            return false;
        }
        record.t = t;
        record.point = ray.at(t);
        record.setFaceNormal(ray, Vec3(0.0, 1.0, 0.0));
        long long cellX = static_cast<long long>(std::floor(record.point.x / checkerSize));
        long long cellZ = static_cast<long long>(std::floor(record.point.z / checkerSize));
        bool even = ((cellX + cellZ) % 2 + 2) % 2 == 0;
        record.material = Material(MaterialType::Diffuse, even ? colorA : colorB, 0.0, 1.5);
        return true;
    }
};

struct PointLight {
    Vec3 position;
    Vec3 color;
    double intensity;
    PointLight(const Vec3& positionValue, const Vec3& colorValue, double intensityValue)
        : position(positionValue), color(colorValue), intensity(intensityValue) {}
};

struct Scene {
    std::vector<Sphere> spheres;
    Plane ground;
    PointLight light;
    Vec3 skyTop;
    Vec3 skyBottom;
    double ambient;
    Scene()
        : ground(0.0, Vec3(0.85, 0.85, 0.85), Vec3(0.25, 0.28, 0.32), 1.0),
          light(Vec3(5.0, 8.0, 4.0), Vec3(1.0, 1.0, 1.0), 1.0),
          skyTop(0.35, 0.55, 0.95),
          skyBottom(0.95, 0.97, 1.0),
          ambient(0.18) {}
    bool hit(const Ray& ray, double tMin, double tMax, HitRecord& record) const {
        HitRecord temporary;
        bool hitAnything = false;
        double closest = tMax;
        if (ground.hit(ray, tMin, closest, temporary)) {
            hitAnything = true;
            closest = temporary.t;
            record = temporary;
        }
        for (const Sphere& sphere : spheres) {
            if (sphere.hit(ray, tMin, closest, temporary)) {
                hitAnything = true;
                closest = temporary.t;
                record = temporary;
            }
        }
        return hitAnything;
    }
};

Scene makeScene(const std::string& preset) {
    Scene scene;
    if (preset == "sunset") {
        scene.skyTop = Vec3(0.25, 0.25, 0.55);
        scene.skyBottom = Vec3(1.0, 0.55, 0.30);
        scene.light = PointLight(Vec3(-6.0, 2.5, 3.0), Vec3(1.0, 0.62, 0.35), 1.25);
        scene.ground = Plane(0.0, Vec3(0.75, 0.62, 0.55), Vec3(0.30, 0.22, 0.28), 1.0);
        scene.ambient = 0.12;
    } else if (preset == "studio") {
        scene.skyTop = Vec3(0.92, 0.94, 0.97);
        scene.skyBottom = Vec3(0.98, 0.98, 0.99);
        scene.light = PointLight(Vec3(3.0, 7.0, 6.0), Vec3(1.0, 1.0, 1.0), 0.9);
        scene.ground = Plane(0.0, Vec3(0.92, 0.92, 0.92), Vec3(0.55, 0.58, 0.62), 1.0);
        scene.ambient = 0.30;
    }
    scene.spheres.push_back(Sphere(Vec3(-1.7, 0.8, -1.2), 0.8,
        Material(MaterialType::Diffuse, Vec3(0.15, 0.35, 0.85), 0.0, 1.5)));
    scene.spheres.push_back(Sphere(Vec3(0.0, 0.95, -1.0), 0.95,
        Material(MaterialType::Glass, Vec3(1.0, 1.0, 1.0), 0.0, 1.5)));
    scene.spheres.push_back(Sphere(Vec3(1.8, 0.8, -1.2), 0.8,
        Material(MaterialType::Metal, Vec3(0.90, 0.65, 0.25), 0.08, 1.5)));
    scene.spheres.push_back(Sphere(Vec3(0.75, 0.35, 0.75), 0.35,
        Material(MaterialType::Diffuse, Vec3(0.85, 0.18, 0.15), 0.0, 1.5)));
    scene.spheres.push_back(Sphere(Vec3(-0.75, 0.45, -2.8), 0.45,
        Material(MaterialType::Metal, Vec3(0.75, 0.78, 0.82), 0.25, 1.5)));
    scene.spheres.push_back(Sphere(Vec3(2.6, 0.4, -3.0), 0.4,
        Material(MaterialType::Diffuse, Vec3(0.20, 0.70, 0.35), 0.0, 1.5)));
    return scene;
}

struct Camera {
    Vec3 origin;
    Vec3 lowerLeft;
    Vec3 horizontal;
    Vec3 vertical;
    Camera(const Vec3& lookFrom, const Vec3& lookAt, const Vec3& up, double verticalFovDegrees,
           double aspectRatio) {
        double theta = verticalFovDegrees * kPi / 180.0;
        double height = 2.0 * std::tan(theta / 2.0);
        double width = aspectRatio * height;
        Vec3 w = unitVector(lookFrom - lookAt);
        Vec3 u = unitVector(cross(up, w));
        Vec3 v = cross(w, u);
        origin = lookFrom;
        horizontal = width * u;
        vertical = height * v;
        lowerLeft = origin - horizontal / 2.0 - vertical / 2.0 - w;
    }
    Ray getRay(double s, double t) const {
        return Ray(origin, lowerLeft + s * horizontal + t * vertical - origin);
    }
};

Vec3 directLight(const Scene& scene, const HitRecord& record) {
    Vec3 toLight = scene.light.position - record.point;
    double distance = toLight.length();
    Vec3 lightDirection = toLight / distance;
    double diffuse = std::max(0.0, dot(record.normal, lightDirection));
    if (diffuse <= 0.0) {
        return Vec3(0.0, 0.0, 0.0);
    }
    Ray shadowRay(record.point + record.normal * kEpsilon, lightDirection);
    HitRecord shadowRecord;
    if (scene.hit(shadowRay, kEpsilon, distance - kEpsilon, shadowRecord)) {
        if (shadowRecord.material.type != MaterialType::Glass) {
            return Vec3(0.0, 0.0, 0.0);
        }
        diffuse *= 0.55;
    }
    double attenuation = scene.light.intensity / (1.0 + 0.012 * distance * distance);
    return diffuse * attenuation * scene.light.color;
}

Vec3 trace(const Ray& ray, const Scene& scene, int depth, Rng& rng, std::atomic<long long>& rayCount) {
    rayCount.fetch_add(1, std::memory_order_relaxed);
    if (depth <= 0) {
        return Vec3(0.0, 0.0, 0.0);
    }
    HitRecord record;
    if (!scene.hit(ray, kEpsilon, std::numeric_limits<double>::infinity(), record)) {
        Vec3 unitDirection = unitVector(ray.direction);
        double blend = 0.5 * (unitDirection.y + 1.0);
        return (1.0 - blend) * scene.skyBottom + blend * scene.skyTop;
    }
    const Material& material = record.material;
    if (material.type == MaterialType::Diffuse) {
        Vec3 scatterDirection = record.normal + rng.randomUnitVector();
        if (scatterDirection.nearZero()) {
            scatterDirection = record.normal;
        }
        Vec3 direct = directLight(scene, record);
        Vec3 bounce = trace(Ray(record.point, scatterDirection), scene, depth - 1, rng, rayCount);
        Vec3 lighting = Vec3(scene.ambient, scene.ambient, scene.ambient) + direct + 0.45 * bounce;
        return material.albedo * lighting;
    }
    if (material.type == MaterialType::Metal) {
        Vec3 reflected = reflect(unitVector(ray.direction), record.normal);
        Vec3 scattered = reflected + material.fuzz * rng.randomInUnitSphere();
        if (dot(scattered, record.normal) <= 0.0) {
            return Vec3(0.0, 0.0, 0.0);
        }
        Vec3 direct = directLight(scene, record);
        Vec3 bounce = trace(Ray(record.point, scattered), scene, depth - 1, rng, rayCount);
        return material.albedo * (bounce + 0.25 * direct);
    }
    double ratio = record.frontFace ? (1.0 / material.indexOfRefraction) : material.indexOfRefraction;
    Vec3 unitDirection = unitVector(ray.direction);
    double cosTheta = std::min(dot(-unitDirection, record.normal), 1.0);
    double sinTheta = std::sqrt(std::max(0.0, 1.0 - cosTheta * cosTheta));
    bool cannotRefract = ratio * sinTheta > 1.0;
    Vec3 direction;
    if (cannotRefract || schlick(cosTheta, ratio) > rng.nextDouble()) {
        direction = reflect(unitDirection, record.normal);
    } else {
        direction = refract(unitDirection, record.normal, ratio);
    }
    return material.albedo * trace(Ray(record.point, direction), scene, depth - 1, rng, rayCount);
}

struct RenderOptions {
    int width;
    int height;
    int samples;
    int depth;
    int threads;
    std::string output;
    std::string sceneName;
    bool ascii;
    RenderOptions()
        : width(640), height(360), samples(32), depth(8), threads(0),
          output("ray-tracer.ppm"), sceneName("classic"), ascii(false) {}
};

std::vector<Vec3> renderImage(const RenderOptions& options, long long& rayTotal, double& elapsedMs) {
    Scene scene = makeScene(options.sceneName);
    double aspect = static_cast<double>(options.width) / static_cast<double>(options.height);
    Camera camera(Vec3(0.0, 1.35, 5.6), Vec3(0.0, 0.8, -1.2), Vec3(0.0, 1.0, 0.0), 42.0, aspect);
    std::vector<Vec3> pixels(static_cast<std::size_t>(options.width * options.height));
    std::atomic<int> nextRow(0);
    std::atomic<long long> rayCount(0);
    int threadCount = options.threads;
    if (threadCount <= 0) {
        unsigned int hardware = std::thread::hardware_concurrency();
        threadCount = hardware == 0 ? 4 : static_cast<int>(hardware);
    }
    threadCount = std::max(1, std::min(threadCount, options.height));
    auto start = std::chrono::steady_clock::now();
    std::vector<std::thread> workers;
    for (int worker = 0; worker < threadCount; ++worker) {
        workers.emplace_back([&]() {
            while (true) {
                int row = nextRow.fetch_add(1, std::memory_order_relaxed);
                if (row >= options.height) {
                    break;
                }
                int y = options.height - 1 - row;
                for (int x = 0; x < options.width; ++x) {
                    Vec3 color(0.0, 0.0, 0.0);
                    for (int sample = 0; sample < options.samples; ++sample) {
                        std::uint64_t seed = 1469598103934665603ULL;
                        seed ^= static_cast<std::uint64_t>(x + 1) * 1099511628211ULL;
                        seed ^= static_cast<std::uint64_t>(y + 1) * 14029467366897019727ULL;
                        seed ^= static_cast<std::uint64_t>(sample + 1) * 11400714819323198485ULL;
                        Rng rng(seed);
                        double u = (x + rng.nextDouble()) / std::max(1, options.width - 1);
                        double v = (y + rng.nextDouble()) / std::max(1, options.height - 1);
                        color += trace(camera.getRay(u, v), scene, options.depth, rng, rayCount);
                    }
                    color = color / static_cast<double>(options.samples);
                    color.x = std::sqrt(clampValue(color.x, 0.0, 1.0));
                    color.y = std::sqrt(clampValue(color.y, 0.0, 1.0));
                    color.z = std::sqrt(clampValue(color.z, 0.0, 1.0));
                    pixels[static_cast<std::size_t>(row * options.width + x)] = color;
                }
            }
        });
    }
    for (std::thread& worker : workers) {
        worker.join();
    }
    auto finish = std::chrono::steady_clock::now();
    elapsedMs = std::chrono::duration<double, std::milli>(finish - start).count();
    rayTotal = rayCount.load();
    return pixels;
}

bool writePpm(const std::string& path, const std::vector<Vec3>& pixels, int width, int height) {
    std::ofstream out(path, std::ios::binary);
    if (!out) {
        return false;
    }
    out << "P6\n" << width << ' ' << height << "\n255\n";
    for (const Vec3& pixel : pixels) {
        unsigned char rgb[3];
        rgb[0] = static_cast<unsigned char>(255.999 * clampValue(pixel.x, 0.0, 1.0));
        rgb[1] = static_cast<unsigned char>(255.999 * clampValue(pixel.y, 0.0, 1.0));
        rgb[2] = static_cast<unsigned char>(255.999 * clampValue(pixel.z, 0.0, 1.0));
        out.write(reinterpret_cast<const char*>(rgb), 3);
    }
    return static_cast<bool>(out);
}

void printAscii(const std::vector<Vec3>& pixels, int width, int height) {
    const char* shades = " .:-=+*#%@";
    int columns = 96;
    int rows = 32;
    for (int row = 0; row < rows; ++row) {
        for (int column = 0; column < columns; ++column) {
            int x = column * width / columns;
            int y = row * height / rows;
            const Vec3& pixel = pixels[static_cast<std::size_t>(y * width + x)];
            double luminance = 0.2126 * pixel.x + 0.7152 * pixel.y + 0.0722 * pixel.z;
            int index = static_cast<int>(clampValue(luminance, 0.0, 0.999) * 10.0);
            std::cout << shades[index];
        }
        std::cout << '\n';
    }
}

std::uint64_t checksumPixels(const std::vector<Vec3>& pixels) {
    std::uint64_t hash = 1469598103934665603ULL;
    for (const Vec3& pixel : pixels) {
        const double channels[3] = {pixel.x, pixel.y, pixel.z};
        for (double channel : channels) {
            std::uint64_t bits = static_cast<std::uint64_t>(
                static_cast<unsigned char>(255.999 * clampValue(channel, 0.0, 1.0)));
            hash ^= bits;
            hash *= 1099511628211ULL;
        }
    }
    return hash;
}

bool nearlyEqual(double a, double b, double tolerance) {
    return std::fabs(a - b) <= tolerance;
}

int runSelftest() {
    int passed = 0;
    int total = 0;
    auto check = [&](bool condition, const std::string& label) {
        ++total;
        if (condition) {
            ++passed;
            std::cout << "PASS " << label << '\n';
        } else {
            std::cout << "FAIL " << label << '\n';
        }
    };
    Vec3 a(1.0, 2.0, 3.0);
    Vec3 b(4.0, -5.0, 6.0);
    check(nearlyEqual(dot(a, b), 12.0, 1e-9), "dot product exact");
    Vec3 crossed = cross(Vec3(1.0, 0.0, 0.0), Vec3(0.0, 1.0, 0.0));
    check(nearlyEqual(crossed.z, 1.0, 1e-9) && nearlyEqual(crossed.length(), 1.0, 1e-9),
          "cross product exact");
    check(nearlyEqual(unitVector(Vec3(3.0, 4.0, 0.0)).length(), 1.0, 1e-9), "unit vector length");
    Sphere sphere(Vec3(0.0, 0.0, -5.0), 1.0, Material());
    HitRecord record;
    bool hit = sphere.hit(Ray(Vec3(0.0, 0.0, 0.0), Vec3(0.0, 0.0, -1.0)), 0.001, 100.0, record);
    check(hit && nearlyEqual(record.t, 4.0, 1e-9), "ray sphere intersection t equals 4");
    check(hit && nearlyEqual(record.normal.z, 1.0, 1e-9) && record.frontFace,
          "sphere outward normal and front face");
    check(!sphere.hit(Ray(Vec3(0.0, 3.0, 0.0), Vec3(0.0, 0.0, -1.0)), 0.001, 100.0, record),
          "ray misses sphere");
    Plane plane(0.0, Vec3(1.0, 1.0, 1.0), Vec3(0.0, 0.0, 0.0), 1.0);
    bool planeHit = plane.hit(Ray(Vec3(0.25, 2.0, 0.25), Vec3(0.0, -1.0, 0.0)), 0.001, 100.0, record);
    check(planeHit && nearlyEqual(record.t, 2.0, 1e-9), "ray plane intersection t equals 2");
    Vec3 reflected = reflect(unitVector(Vec3(1.0, -1.0, 0.0)), Vec3(0.0, 1.0, 0.0));
    check(nearlyEqual(reflected.x, std::sqrt(0.5), 1e-9) &&
          nearlyEqual(reflected.y, std::sqrt(0.5), 1e-9), "reflection direction exact");
    double incidentAngle = 45.0 * kPi / 180.0;
    Vec3 incident(std::sin(incidentAngle), -std::cos(incidentAngle), 0.0);
    Vec3 refracted = refract(incident, Vec3(0.0, 1.0, 0.0), 1.0 / 1.5);
    double refractedAngle = std::asin(clampValue(refracted.x, -1.0, 1.0));
    double expectedAngle = std::asin(std::sin(incidentAngle) / 1.5);
    check(nearlyEqual(refractedAngle, expectedAngle, 1e-9), "refraction follows Snell law");
    check(nearlyEqual(schlick(1.0, 1.0 / 1.5), 0.04, 1e-9), "Schlick normal incidence 0.04");
    check(nearlyEqual(schlick(0.0, 1.0 / 1.5), 1.0, 1e-9), "Schlick grazing angle 1");
    Rng first(42);
    Rng second(42);
    check(first.nextDouble() == second.nextDouble(), "deterministic RNG repeatable");
    RenderOptions small;
    small.width = 48;
    small.height = 27;
    small.samples = 8;
    small.depth = 6;
    small.threads = 1;
    long long raysOne = 0;
    double msOne = 0.0;
    std::vector<Vec3> imageOne = renderImage(small, raysOne, msOne);
    small.threads = 4;
    long long raysFour = 0;
    double msFour = 0.0;
    std::vector<Vec3> imageFour = renderImage(small, raysFour, msFour);
    std::uint64_t checksumOne = checksumPixels(imageOne);
    std::uint64_t checksumFour = checksumPixels(imageFour);
    check(imageOne.size() == 48u * 27u, "small render pixel count");
    check(checksumOne == checksumFour && raysOne == raysFour,
          "multithreaded render deterministic checksum");
    const Vec3& center = imageOne[static_cast<std::size_t>(13 * 48 + 24)];
    const Vec3& corner = imageOne[0];
    check(center.length() > 0.05 && corner.z > corner.x, "center object and sky corner pixels");
    double luminanceSum = 0.0;
    for (const Vec3& pixel : imageOne) {
        luminanceSum += 0.2126 * pixel.x + 0.7152 * pixel.y + 0.0722 * pixel.z;
    }
    double meanLuminance = luminanceSum / static_cast<double>(imageOne.size());
    check(meanLuminance > 0.25 && meanLuminance < 0.90, "mean luminance in sane range");
    std::cout << "Selftest checksum " << checksumOne << ", rays " << raysOne
              << ", mean luminance " << meanLuminance << '\n';
    std::cout << "Selftest " << passed << " of " << total << " passed\n";
    return passed == total ? 0 : 1;
}

void printUsage() {
    std::cout << "P8 Ray Tracer\n"
              << "Usage: ray-tracer [--width N] [--height N] [--samples N] [--depth N]\n"
              << "                  [--threads N] [--scene classic|sunset|studio]\n"
              << "                  [--output file.ppm] [--ascii] [--selftest] [--help]\n"
              << "Defaults: 640x360, 32 samples, depth 8, classic scene, ray-tracer.ppm\n";
}

bool parseInteger(const std::string& text, int& value) {
    if (text.empty()) {
        return false;
    }
    char* end = nullptr;
    long parsed = std::strtol(text.c_str(), &end, 10);
    if (end == text.c_str() || *end != '\0') {
        return false;
    }
    value = static_cast<int>(parsed);
    return true;
}

}

int main(int argc, char* argv[]) {
    RenderOptions options;
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        auto needValue = [&](const std::string& name) -> std::string {
            if (i + 1 >= argc) {
                std::cerr << "Missing value for " << name << '\n';
                return "";
            }
            return argv[++i];
        };
        if (arg == "--help" || arg == "-h") {
            printUsage();
            return 0;
        }
        if (arg == "--selftest") {
            return runSelftest();
        }
        if (arg == "--ascii") {
            options.ascii = true;
            continue;
        }
        if (arg == "--width" || arg == "--height" || arg == "--samples" ||
            arg == "--depth" || arg == "--threads") {
            std::string text = needValue(arg);
            int value = 0;
            if (text.empty() || !parseInteger(text, value)) {
                std::cerr << "Invalid integer for " << arg << ": " << text << '\n';
                return 2;
            }
            if (arg == "--width") options.width = value;
            if (arg == "--height") options.height = value;
            if (arg == "--samples") options.samples = value;
            if (arg == "--depth") options.depth = value;
            if (arg == "--threads") options.threads = value;
            continue;
        }
        if (arg == "--output") {
            options.output = needValue(arg);
            if (options.output.empty()) return 2;
            continue;
        }
        if (arg == "--scene") {
            options.sceneName = needValue(arg);
            if (options.sceneName.empty()) return 2;
            continue;
        }
        std::cerr << "Unknown argument: " << arg << '\n';
        printUsage();
        return 2;
    }
    if (options.width < 16 || options.width > 3840) {
        std::cerr << "Width must be between 16 and 3840\n";
        return 2;
    }
    if (options.height < 16 || options.height > 2160) {
        std::cerr << "Height must be between 16 and 2160\n";
        return 2;
    }
    if (options.samples < 1 || options.samples > 1024) {
        std::cerr << "Samples must be between 1 and 1024\n";
        return 2;
    }
    if (options.depth < 1 || options.depth > 50) {
        std::cerr << "Depth must be between 1 and 50\n";
        return 2;
    }
    if (options.threads < 0 || options.threads > 64) {
        std::cerr << "Threads must be between 0 and 64, where 0 means automatic\n";
        return 2;
    }
    if (options.sceneName != "classic" && options.sceneName != "sunset" &&
        options.sceneName != "studio") {
        std::cerr << "Scene must be classic, sunset, or studio\n";
        return 2;
    }
    long long rayTotal = 0;
    double elapsedMs = 0.0;
    std::vector<Vec3> pixels = renderImage(options, rayTotal, elapsedMs);
    if (!writePpm(options.output, pixels, options.width, options.height)) {
        std::cerr << "Could not write output file: " << options.output << '\n';
        return 1;
    }
    int usedThreads = options.threads;
    if (usedThreads <= 0) {
        unsigned int hardware = std::thread::hardware_concurrency();
        usedThreads = hardware == 0 ? 4 : static_cast<int>(hardware);
    }
    std::cout << "Rendered " << options.width << 'x' << options.height << " scene "
              << options.sceneName << " with " << options.samples << " samples, depth "
              << options.depth << ", " << usedThreads << " threads\n";
    std::cout << "Rays traced " << rayTotal << " in " << elapsedMs << " ms ("
              << (elapsedMs > 0.0 ? rayTotal / elapsedMs : 0.0) << " rays per ms)\n";
    std::cout << "Wrote " << options.output << " checksum " << checksumPixels(pixels) << '\n';
    if (options.ascii) {
        printAscii(pixels, options.width, options.height);
    }
    return 0;
}
