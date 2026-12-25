#pragma once

#include "../scenery/textdsf.hh"
#include <osmium/handler/node_locations_for_ways.hpp>
#include <osmium/index/map/flex_mem.hpp>
#include <osmium/io/pbf_input.hpp>
#include <osmium/handler.hpp>
#include <osmium/visitor.hpp>
#include <string>

namespace osmxp::convert {
  
  void worker(
    const std::string& filename, const std::string& output_dir,
    const osmxp::scenery::Bounds& bounds
  );
}

using Index = osmium::index::map::FlexMem<osmium::unsigned_object_id_type, osmium::Location>;
using LocationHandler = osmium::handler::NodeLocationsForWays<Index>;