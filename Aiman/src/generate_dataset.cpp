// Usage: generate_dataset <rows> <output.bin>
#include "../include/dataset.hpp"
#include <chrono>

int main(int argc, char** argv) {
    try {
        if (argc != 3) throw std::runtime_error("usage: generate_dataset <rows> <output.bin>");
        const long long rows = std::stoll(argv[1]);
        if (rows < 1000) throw std::runtime_error("rows must be at least 1000");

        const auto start = std::chrono::high_resolution_clock::now();
        const data::Dataset d = data::generate(static_cast<std::uint64_t>(rows));
        data::save(argv[2], d);
        const auto end = std::chrono::high_resolution_clock::now();

        std::cout << "Wrote " << rows << " rows to " << argv[2] << " in "
                  << std::chrono::duration<double, std::milli>(end - start).count() << " ms\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "ERROR: " << e.what() << "\n";
        return 1;
    }
}
