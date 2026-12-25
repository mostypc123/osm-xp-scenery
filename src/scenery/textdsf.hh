#pragma once

#include <fstream>
#include <format>
#include <string>
#include <vector>

namespace osmxp::scenery {

  struct Coords {
    double lon;
    double lat;

    std::string get_lonlat() const {
      return std::format("{} {}", lon, lat);
    }
  };

  struct Bounds {
    double west;
    double east;
    double south;
    double north;
  };

  class TextDSF {
  public:
    TextDSF(
      const std::string& network,
      const std::string& fname,
      const Bounds& bounds
    ): network(network), f(fname) {
      if (!f) throw std::runtime_error("cannot open " + fname);

      add_text_ln(std::format("PROPERTY sim/west {}", bounds.west));
      add_text_ln(std::format("PROPERTY sim/east {}", bounds.east));
      add_text_ln(std::format("PROPERTY sim/south {}", bounds.south));
      add_text_ln(std::format("PROPERTY sim/north {}", bounds.north));

      add_text_ln(std::format("NETWORK_DEF {}", network));
    }

    void add_text_ln(const std::string& s) {
      f << s << '\n';
    }

    void add_road(
      const std::vector<Coords>& way,
      const int subtype = 10,
      const short level = 0
    ) {
      if (way.size() < 2) return;

      const auto start_id = next_junction_id++;
      const auto end_id = next_junction_id++;

      add_text_ln(std::format(
        "BEGIN_SEGMENT 0 {} {} {} {}",
        subtype, start_id, way.front().get_lonlat(), level
      ));

      for (std::size_t i = 1; i + 1 < way.size(); ++i) {
        add_text_ln(std::format(
          "SHAPE_POINT {} {}", way[i].get_lonlat(), level
        ));
      }

      add_text_ln(std::format(
        "END_SEGMENT {} {} {}",
        end_id, way.back().get_lonlat(), level
      ));
    }

  private:
    const std::string network;
    std::ofstream f;
    unsigned int next_junction_id = 1;
  };

}