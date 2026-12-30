// Usage: validate_dataset <file.bin>      Exit code 0 = all checks passed.
#include "../include/dataset.hpp"

int main(int argc, char** argv) {
    try {
        if (argc != 2) throw std::runtime_error("usage: validate_dataset <file.bin>");
        data::Header h{};
        const data::Dataset d = data::load(argv[1], &h);
        std::cout << argv[1] << ": " << h.rows << " rows\n";

        bool ok = data::report("Checksum X", data::checksum(d.x.data(), h.rows) == h.checksumX,
                               std::to_string(h.checksumX));
        ok &= data::report("Checksum Y", data::checksum(d.y.data(), h.rows) == h.checksumY,
                           std::to_string(h.checksumY));
        ok &= data::validate(d);
        std::cout << (ok ? "RESULT: VALID\n" : "RESULT: INVALID\n");
        return ok ? 0 : 1;
    } catch (const std::exception& e) {
        std::cerr << "ERROR: " << e.what() << "\n";
        return 1;
    }
}
