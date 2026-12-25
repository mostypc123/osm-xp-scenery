#include "../scenery/textdsf.hh"
#include <filesystem>
#include "worker.hh"
#include <algorithm>
#include <cmath>
#include <map>
#include <optional>
#include <vector>
#include <print>

namespace osmxp::convert {

  namespace {

    using Tile = std::pair<int, int>;

    bool same_point(
      const scenery::Coords& a, const scenery::Coords& b
    ) {
      constexpr double epsilon = 1e-10;
      return std::abs(a.lon - b.lon) <= epsilon &&
        std::abs(a.lat - b.lat) <= epsilon;
    }

    std::optional<std::pair<scenery::Coords, scenery::Coords>> clip_segment(
      const scenery::Coords& a, const scenery::Coords& b,
      const scenery::Bounds& bounds
    ) {
      const double dx = b.lon - a.lon;
      const double dy = b.lat - a.lat;
      double first = 0.0;
      double last = 1.0;

      const auto clip = [&](double p, double q) {
        if (p == 0.0) return q >= 0.0;
        const double ratio = q / p;
        if (p < 0.0) {
          if (ratio > last) return false;
          first = std::max(first, ratio);
        } else {
          if (ratio < first) return false;
          last = std::min(last, ratio);
        }
        return true;
      };

      if (!clip(-dx, a.lon - bounds.west) ||
          !clip(dx, bounds.east - a.lon) ||
          !clip(-dy, a.lat - bounds.south) ||
          !clip(dy, bounds.north - a.lat) || first > last) {
        return std::nullopt;
      }

      const auto point_at = [&](double t) {
        return scenery::Coords{
          .lon = std::clamp(a.lon + t * dx, bounds.west, bounds.east),
          .lat = std::clamp(a.lat + t * dy, bounds.south, bounds.north)
        };
      };
      return std::pair{point_at(first), point_at(last)};
    }

    void append_clipped_segment(
      std::vector<std::vector<scenery::Coords>>& fragments,
      const scenery::Coords& a, const scenery::Coords& b,
      const scenery::Bounds& bounds
    ) {
      const auto clipped = clip_segment(a, b, bounds);
      if (!clipped || same_point(clipped->first, clipped->second)) return;

      if (fragments.empty() || fragments.back().empty() ||
          !same_point(fragments.back().back(), clipped->first)) {
        fragments.push_back({clipped->first});
      }
      if (!same_point(fragments.back().back(), clipped->second)) {
        fragments.back().push_back(clipped->second);
      }
    }

  }

  struct RoadHandler : public osmium::handler::Handler {
    RoadHandler(
      const std::string& _filename, const std::string& _output_dir,
      const osmxp::scenery::Bounds& bounds
    ): filename(_filename), output_dir(_output_dir) {
      if (!std::isfinite(bounds.west) || !std::isfinite(bounds.east) ||
          !std::isfinite(bounds.south) || !std::isfinite(bounds.north) ||
          bounds.west < -180.0 || bounds.east > 180.0 ||
          bounds.south < -90.0 || bounds.north > 90.0 ||
          bounds.west >= bounds.east || bounds.south >= bounds.north) {
        throw std::invalid_argument("invalid geographic bounds");
      }

      west_tile = static_cast<int>(std::floor(bounds.west));
      east_tile = static_cast<int>(std::ceil(bounds.east)) - 1;
      south_tile = static_cast<int>(std::floor(bounds.south));
      north_tile = static_cast<int>(std::ceil(bounds.north)) - 1;
    }

    const std::string& filename;
    const std::string& output_dir;
    int west_tile;
    int east_tile;
    int south_tile;
    int north_tile;
    std::map<Tile, scenery::TextDSF> tile_dsfs;

    scenery::TextDSF& dsf_for_tile(int lon, int lat) {
      const Tile tile{lon, lat};
      const auto input_name = std::filesystem::path{filename}.filename().string();
      const auto output = std::filesystem::path{output_dir} /
        std::format("{}-{}-{}-PlainDSF.txt", input_name, lon, lat);
      const auto [it, inserted] = tile_dsfs.try_emplace(
        tile, "lib/g10/roads_EU.net", output.string(),
        scenery::Bounds{
          .west = static_cast<double>(lon),
          .east = static_cast<double>(lon + 1),
          .south = static_cast<double>(lat),
          .north = static_cast<double>(lat + 1)
        }
      );
      (void) inserted;
      return it->second;
    }

    // todo handle types of ways correctly
    void way(const osmium::Way& way) {
      if (
        !way.tags().has_key("highway") && 
        !way.tags().has_key("power")
      ) return;
      if (way.nodes().size() < 2) return;

      std::println(
        "Converting way {} {}",
        way.id(), way.tags().get_value_by_key("name", "")
      );

      std::vector<scenery::Coords> coords;
      coords.reserve(way.nodes().size());

      for (const auto& node : way.nodes()) {
        const auto loc = node.location();
        if (!loc.valid()) continue;

        coords.push_back({loc.lon(), loc.lat()});
      }

      if (coords.size() < 2) return;

      const char* type = way.tags()["highway"];
      if (!type) return;
      const std::string_view highway{type};
      int t = 220;
      const short level = (
        way.tags().has_tag("bridge", "no") || 
        !way.tags().has_key("bridge") ? 0 : 1
      );

      if (!way.tags().has_key("power")) {
        if (highway == "motorway" || highway == "motorway_link") {
          t = 100;
        } else if (highway == "trunk" || highway == "trunk_link") {
          t = 110;
        } else if (highway == "primary" || highway == "primary_link") {
          t = 10;
        } else if (highway == "secondary" || highway == "secondary_link") {
          t = 30; 
        } else if (highway == "tertiary" || highway == "tertiary_link") {
          t = 50;
        } else if (highway == "residential") {
          t = 50;
        } else if (highway == "living_street") {
          t = 69;
        } else {
          return;
        }
      }

      auto min_lon = coords.front().lon;
      auto max_lon = coords.front().lon;
      auto min_lat = coords.front().lat;
      auto max_lat = coords.front().lat;
      for (const auto& coord : coords) {
        min_lon = std::min(min_lon, coord.lon);
        max_lon = std::max(max_lon, coord.lon);
        min_lat = std::min(min_lat, coord.lat);
        max_lat = std::max(max_lat, coord.lat);
      }

      int first_lon_tile = static_cast<int>(std::floor(min_lon));
      int first_lat_tile = static_cast<int>(std::floor(min_lat));
      if (min_lon == first_lon_tile) --first_lon_tile;
      if (min_lat == first_lat_tile) --first_lat_tile;
      const int last_lon_tile = static_cast<int>(std::floor(max_lon));
      const int last_lat_tile = static_cast<int>(std::floor(max_lat));

      first_lon_tile = std::max(first_lon_tile, west_tile);
      first_lat_tile = std::max(first_lat_tile, south_tile);
      const int clipped_last_lon = std::min(last_lon_tile, east_tile);
      const int clipped_last_lat = std::min(last_lat_tile, north_tile);

      for (int lon = first_lon_tile; lon <= clipped_last_lon; ++lon) {
        for (int lat = first_lat_tile; lat <= clipped_last_lat; ++lat) {
          const scenery::Bounds tile_bounds{
            .west = static_cast<double>(lon),
            .east = static_cast<double>(lon + 1),
            .south = static_cast<double>(lat),
            .north = static_cast<double>(lat + 1)
          };
          std::vector<std::vector<scenery::Coords>> fragments;
          for (std::size_t i = 1; i < coords.size(); ++i) {
            append_clipped_segment(fragments, coords[i - 1], coords[i], tile_bounds);
          }
          for (const auto& fragment : fragments) {
            if (fragment.size() >= 2) dsf_for_tile(lon, lat).add_road(fragment, t, level);
          }
        }
      }
    }
  };

  void worker(
    const std::string& filename, const std::string& output_dir,
    const osmxp::scenery::Bounds& bounds
  ) {
    std::filesystem::create_directories(output_dir);

    osmium::io::Reader reader{filename,
      osmium::osm_entity_bits::node | osmium::osm_entity_bits::way};

    Index index;
    LocationHandler locations{index};
    locations.ignore_errors();
    RoadHandler roads{filename, output_dir, bounds};

    osmium::apply(reader, locations, roads);
    reader.close();
  }

}