// dataset.hpp - dataset generation, binary file I/O and validation (no MPI needed).
// Role: Data Engineer (Member 3 - Aiman)
#pragma once
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>

namespace data {

constexpr std::uint64_t SEED          = 42;      // fixed seed -> same data on every run
constexpr double        X_MAX         = 10000.0; // X is uniform in [0, 10000)
constexpr std::uint64_t OUTLIER_BLOCK = 1000;    // exactly one outlier in Y per 1000 rows
constexpr double        Z_THRESHOLD   = 3.0;     // |z| > 3 is an outlier

struct Dataset {
    std::vector<double> x; // stats, histogram, sorting, moving average
    std::vector<double> y; // correlated with x, contains the injected outliers
};

// Outliers are injected at a fixed rate, so the correct answer is known in advance.
inline std::uint64_t expectedOutliers(std::uint64_t n) { return n / OUTLIER_BLOCK; }

// Uniform double in [lo, hi). std::uniform_real_distribution may give different
// numbers on different compilers; this conversion gives the same ones everywhere.
inline double uniform(std::mt19937_64& rng, double lo, double hi) {
    const double unit = static_cast<double>(rng() >> 11) / 9007199254740992.0; // 2^53
    return lo + unit * (hi - lo);
}

// X = uniform [0, 10000)
// Y = 0.8 * X + noise in [-1000, 1000), except one outlier per 1000-row block.
inline Dataset generate(std::uint64_t n) {
    Dataset d;
    d.x.resize(n);
    d.y.resize(n);

    std::mt19937_64 rngX(SEED), rngNoise(SEED + 1), rngOutlier(SEED + 2);
    for (std::uint64_t i = 0; i < n; ++i) {
        d.x[i] = uniform(rngX, 0.0, X_MAX);
        d.y[i] = 0.8 * d.x[i] + uniform(rngNoise, -1000.0, 1000.0);
    }
    for (std::uint64_t block = 0; block < expectedOutliers(n); ++block) {
        const std::uint64_t row  = block * OUTLIER_BLOCK + rngOutlier() % OUTLIER_BLOCK;
        const double distance    = uniform(rngOutlier, 21000.0, 26000.0);
        const bool   high        = (rngOutlier() & 1) != 0;
        d.y[row] = 4000.0 + (high ? distance : -distance); // 4000 = mean of Y
    }
    return d;
}

// Checksum of values[0..n), where values[0] is row firstRow of the full column.
// The row number is mixed in, so a value in the wrong place changes the result.
// Chunk checksums simply add up (mod 2^64) to the checksum of the whole column,
// which lets every MPI rank check its own part and combine them with MPI_SUM.
inline std::uint64_t checksum(const double* values, std::uint64_t n, std::uint64_t firstRow = 0) {
    std::uint64_t total = 0;
    for (std::uint64_t i = 0; i < n; ++i) {
        std::uint64_t h;
        std::memcpy(&h, &values[i], sizeof h);
        h += (firstRow + i + 1) * 0x9E3779B97F4A7C15ULL; // SplitMix64 mixing
        h = (h ^ (h >> 30)) * 0xBF58476D1CE4E5B9ULL;
        h = (h ^ (h >> 27)) * 0x94D049BB133111EBULL;
        total += h ^ (h >> 31);
    }
    return total;
}

// ---------------------------------------------------------------- binary file
// Layout: [Header][all X values][all Y values]
struct Header {
    char          magic[8]; // "CSC580D1"
    std::uint64_t rows;
    std::uint64_t checksumX;
    std::uint64_t checksumY;
};
static_assert(sizeof(Header) == 32, "Header must have no padding");
constexpr char MAGIC[9] = "CSC580D1";

inline void save(const std::string& path, const Dataset& d) {
    Header h{};
    std::memcpy(h.magic, MAGIC, 8);
    h.rows      = d.x.size();
    h.checksumX = checksum(d.x.data(), h.rows);
    h.checksumY = checksum(d.y.data(), h.rows);

    std::ofstream f(path, std::ios::binary);
    const auto bytes = static_cast<std::streamsize>(h.rows * sizeof(double));
    f.write(reinterpret_cast<const char*>(&h), sizeof h);
    f.write(reinterpret_cast<const char*>(d.x.data()), bytes);
    f.write(reinterpret_cast<const char*>(d.y.data()), bytes);
    f.close();
    if (!f) throw std::runtime_error("cannot write " + path + " (disk full or bad path?)");
}

// Throws if the file is missing, truncated or not one of ours.
inline Dataset load(const std::string& path, Header* headerOut = nullptr) {
    std::ifstream f(path, std::ios::binary);
    if (!f) throw std::runtime_error("cannot open " + path);
    Header h{};
    f.read(reinterpret_cast<char*>(&h), sizeof h);
    if (!f || std::memcmp(h.magic, MAGIC, 8) != 0)
        throw std::runtime_error(path + " is not a CSC580 dataset file");
    const std::uint64_t dataBytes = std::filesystem::file_size(path) - sizeof h;
    const std::uint64_t rowBytes  = 2 * sizeof(double);
    if (dataBytes % rowBytes != 0 || dataBytes / rowBytes != h.rows)
        throw std::runtime_error(path + " has the wrong size (incomplete copy?)");

    Dataset d;
    d.x.resize(h.rows);
    d.y.resize(h.rows);
    const auto bytes = static_cast<std::streamsize>(h.rows * sizeof(double));
    f.read(reinterpret_cast<char*>(d.x.data()), bytes);
    f.read(reinterpret_cast<char*>(d.y.data()), bytes);
    if (!f) throw std::runtime_error("read error in " + path);
    if (headerOut) *headerOut = h;
    return d;
}

// ----------------------------------------------------------------- validation
inline bool report(const std::string& name, bool ok, const std::string& detail) {
    std::cout << (ok ? "[PASS] " : "[FAIL] ") << name << ": " << detail << "\n";
    return ok;
}

// Checks the contents against what generate() is designed to produce.
inline bool validate(const Dataset& d) {
    const std::uint64_t n = d.x.size();
    if (n < OUTLIER_BLOCK || d.y.size() != n)
        return report("Row count", false, "need X and Y of equal length, at least 1000 rows");

    std::uint64_t notFinite = 0, outOfRange = 0;
    double sumX = 0, sumY = 0;
    for (std::uint64_t i = 0; i < n; ++i) {
        if (!std::isfinite(d.x[i]) || !std::isfinite(d.y[i])) ++notFinite;
        if (!(d.x[i] >= 0.0 && d.x[i] < X_MAX)) ++outOfRange;
        sumX += d.x[i];
        sumY += d.y[i];
    }
    const double meanX = sumX / n, meanY = sumY / n;

    double sxx = 0, syy = 0, sxy = 0;
    for (std::uint64_t i = 0; i < n; ++i) {
        const double dx = d.x[i] - meanX, dy = d.y[i] - meanY;
        sxx += dx * dx;
        syy += dy * dy;
        sxy += dx * dy;
    }
    const double sdX = std::sqrt(sxx / n), sdY = std::sqrt(syy / n);
    const double r   = sxy / std::sqrt(sxx * syy);

    std::uint64_t outliers = 0;
    for (double v : d.y)
        if (std::fabs(v - meanY) > Z_THRESHOLD * sdY) ++outliers;

    // Theory for uniform [0, 10000): mean 5000, sd 10000/sqrt(12).
    // Allowed error: 5 standard errors, so it shrinks as n grows.
    const double idealSd   = X_MAX / std::sqrt(12.0);
    const double tolerance = 5.0 * idealSd / std::sqrt(static_cast<double>(n));

    bool ok = true;
    ok &= report("No NaN/Inf", notFinite == 0, std::to_string(notFinite) + " bad rows");
    ok &= report("X in [0, 10000)", outOfRange == 0, std::to_string(outOfRange) + " bad rows");
    ok &= report("Mean of X", std::fabs(meanX - X_MAX / 2) < tolerance,
                 std::to_string(meanX) + " (theory 5000)");
    ok &= report("Std dev of X", std::fabs(sdX - idealSd) < tolerance,
                 std::to_string(sdX) + " (theory " + std::to_string(idealSd) + ")");
    ok &= report("X-Y correlated", r > 0.85 && r < 1.0, "r = " + std::to_string(r));
    ok &= report("Outliers in Y", outliers == expectedOutliers(n),
                 std::to_string(outliers) + " found, " + std::to_string(expectedOutliers(n)) + " injected");
    return ok;
}

} // namespace data
