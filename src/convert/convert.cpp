#include "../common.hh"
#include "worker.hh"
#include "../scenery/textdsf.hh"
#include <filesystem>
#include <string>

#define USAGE_PRINT \
  std::println("usage: {} <input> <output dir> <west> <east> <south> <north>", argv[0]);

int main(int argc, char** argv) {
  if (argc < 7) {
    VERSION_PRINT
    USAGE_PRINT
    return 2;
  }

  if (std::string(argv[1]) == "--help") {
    VERSION_PRINT
    USAGE_PRINT
    return 0;
  }

  std::string input = argv[1];
  std::string output_dir = argv[2];

  if (!std::filesystem::exists(input)) {
    std::println("input {} does not exist", input);
    return 2;
  }

  try {
    osmxp::scenery::Bounds bounds{
      .west = std::stod(argv[3]),
      .east = std::stod(argv[4]),
      .south = std::stod(argv[5]),
      .north = std::stod(argv[6])
    };

    osmxp::convert::worker(input, output_dir, bounds);
  } catch (const std::exception& e) {
    std::println(stderr, "error: {}", e.what());
    return 2;
  }
}