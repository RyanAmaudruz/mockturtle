#include <catch.hpp>

#include <algorithm>
#include <array>
#include <cstdint>
#include <iterator>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include <fmt/format.h>
#include <lorina/genlib.hpp>
#include <mockturtle/algorithms/emap.hpp>
#include <mockturtle/algorithms/simulation.hpp>
#include <mockturtle/generators/arithmetic.hpp>
#include <mockturtle/io/genlib_reader.hpp>

using namespace mockturtle;

namespace
{

/* Ordinary gates are deliberately slower than the two-output FA. */
std::string const recovery_library = R"(GATE inv 1 O=!a; PIN * UNKNOWN 1 999 0.1 0 0.1 0
GATE buf 1 O=a; PIN * UNKNOWN 1 999 0.1 0 0.1 0
GATE zero 0 O=CONST0;
GATE one 0 O=CONST1;
GATE nand2 2 O=!(a*b); PIN * UNKNOWN 1 999 1 0 1 0
GATE and2 3 O=a*b; PIN * UNKNOWN 1 999 1 0 1 0
GATE nor2 2 O=!(a+b); PIN * UNKNOWN 1 999 1 0 1 0
GATE xor2 4 O=a^b; PIN * UNKNOWN 1 999 3 0 3 0
GATE maj3 5 O=a*b+a*c+b*c; PIN * UNKNOWN 1 999 2 0 2 0
GATE fa 6 C=a*b+a*c+b*c;
PIN a UNKNOWN 1 999 0.2 0 0.2 0
PIN b UNKNOWN 1 999 0.3 0 0.3 0
PIN c UNKNOWN 1 999 0.4 0 0.4 0
GATE fa 6 S=a^b^c;
PIN a UNKNOWN 1 999 0.5 0 0.5 0
PIN b UNKNOWN 1 999 0.7 0 0.7 0
PIN c UNKNOWN 1 999 0.9 0 0.9 0
)";

template<unsigned NInputs = 3>
tech_library<NInputs> recovery_tech_library( std::string const& text, tech_library_params const& ps = {} )
{
  std::vector<gate> gates;
  std::istringstream in( text );
  REQUIRE( lorina::read_genlib( in, genlib_reader( gates ) ) == lorina::return_code::success );
  return tech_library<NInputs>( gates, ps );
}

uint32_t count_cells( cell_view<block_network> const& mapped, std::string const& name )
{
  uint32_t count = 0;
  mapped.foreach_gate( [&]( auto n ) {
    REQUIRE( mapped.has_cell( n ) );
    count += mapped.get_cell( n ).name == name;
  } );
  return count;
}

/* Expand the physical cells into one LUT per output pin. Evaluate these
   library functions and pin delays independently of the mapper's cuts. */
template<class Ntk>
std::vector<double> check_recovery_mapping( Ntk const& source, cell_view<block_network> const& mapped,
                                            emap_params const& ps, emap_stats const& st )
{
  REQUIRE_FALSE( st.mapping_error );
  REQUIRE( mapped.num_pis() == source.num_pis() );
  REQUIRE( mapped.num_pos() == source.num_pos() );
  CHECK( mapped.compute_area() == Approx( st.area ) );

  klut_network expanded;
  std::vector<std::array<klut_network::signal, 2>> pins( mapped.size() );
  std::vector<std::array<double, 2>> arrival( mapped.size(), { 0, 0 } );
  pins[mapped.get_node( mapped.get_constant( true ) )][0] = expanded.get_constant( true );
  mapped.foreach_pi( [&]( auto n, auto i ) {
    pins[n][0] = expanded.create_pi();
    arrival[n][0] = ps.arrival_times.empty() ? 0.0 : ps.arrival_times[i];
  } );
  mapped.foreach_gate( [&]( auto n ) {
    REQUIRE( mapped.has_cell( n ) );
    CHECK( mapped.fanout_size( n ) > 0 );
    auto const& gates = mapped.get_cell( n ).gates;
    REQUIRE( gates.size() == mapped.num_outputs( n ) );
    for ( auto pin = 0u; pin < gates.size(); ++pin )
    {
      auto const& g = gates[pin];
      REQUIRE( g.pins.size() == mapped.fanin_size( n ) );
      CHECK( g.function == mapped.node_function_pin( n, pin ) );
      std::vector<klut_network::signal> children( g.pins.size() );
      mapped.foreach_fanin( n, [&]( auto f, auto i ) {
        REQUIRE_FALSE( mapped.is_complemented( f ) );
        auto const leaf = mapped.get_node( f );
        auto const port = mapped.get_output_pin( f );
        auto const& name = gates.front().pins[i].name;
        auto const arc = std::find_if( g.pins.begin(), g.pins.end(), [&]( auto const& p ) { return p.name == name; } );
        REQUIRE( arc != g.pins.end() );
        children[std::distance( g.pins.begin(), arc )] = pins[leaf][port];
        arrival[n][pin] = std::max( arrival[n][pin], arrival[leaf][port] + std::max( arc->rise_block_delay, arc->fall_block_delay ) );
      } );
      pins[n][pin] = expanded.create_node( children, g.function );
    }
  } );
  std::vector<double> output_arrivals;
  double delay = 0;
  mapped.foreach_po( [&]( auto f ) {
    auto const n = mapped.get_node( f );
    auto const pin = mapped.get_output_pin( f );
    expanded.create_po( pins[n][pin] );
    output_arrivals.push_back( arrival[n][pin] );
    delay = std::max( delay, arrival[n][pin] );
  } );
  CHECK( delay == Approx( st.delay ) );
  default_simulator<kitty::dynamic_truth_table> sim( source.num_pis() );
  CHECK( simulate<kitty::dynamic_truth_table>( expanded, sim ) == simulate<kitty::dynamic_truth_table>( source, sim ) );
  for ( auto i = 0u; i < ps.required_times.size(); ++i )
    CHECK( output_arrivals[i] <= ps.required_times[i] + 0.0005f );
  return output_arrivals;
}

} // namespace

TEST_CASE( "Emap retains physical full adders with unused outputs", "[emap][emap_recovery]" )
{
  auto lib = recovery_tech_library( recovery_library );
  for ( auto rounds : { 1u, 4u } )
  {
    for ( auto carry_only : { false, true } )
    {
      for ( auto phases : { 1u, 2u, 3u } )
      {
        CAPTURE( rounds, carry_only, phases );
        bool const inverted = phases & 2;
        aig_network aig;
        auto a = aig.create_pi(), b = aig.create_pi(), c = aig.create_pi();
        auto const [sum, carry] = full_adder( aig, a, b, c );
        // Tuple discovery requires a source fanout on the lower-index sum.
        // Its dangling consumer disappears from the cover, leaving only carry.
        if ( carry_only )
          aig.create_and( sum, a );
        auto live = carry_only ? carry : sum;
        if ( phases & 1 )
          aig.create_po( live );
        if ( inverted )
          aig.create_po( !live );
        emap_params ps;
        ps.map_multioutput = true;
        ps.area_flow_rounds = rounds;
        ps.ela_rounds = rounds;
        emap_stats st;
        auto mapped = emap( aig, lib, ps, &st );
        check_recovery_mapping( aig, mapped, ps, st );
        emap_stats lut_stats;
        auto const luts = emap_klut( aig, lib, ps, &lut_stats );
        CHECK( simulate<kitty::dynamic_truth_table>( luts, default_simulator<kitty::dynamic_truth_table>( 3 ) ) ==
               simulate<kitty::dynamic_truth_table>( aig, default_simulator<kitty::dynamic_truth_table>( 3 ) ) );
        CHECK( st.multioutput_gates == 1u );
        CHECK( lut_stats.multioutput_gates == 1u );
        CHECK( lut_stats.area == Approx( st.area ) );

        if ( phases & 1 )
        {
          auto const f = mapped.po_at( 0 );
          REQUIRE( mapped.get_cell( mapped.get_node( f ) ).name == "fa" );
          CHECK( mapped.get_cell( mapped.get_node( f ) ).gates[mapped.get_output_pin( f )].output_name == ( carry_only ? "C" : "S" ) );
        }
        CHECK( count_cells( mapped, "fa" ) == 1u );
        CHECK( count_cells( mapped, "inv" ) == uint32_t( inverted ) );
        CHECK( mapped.num_gates() == ( inverted ? 2u : 1u ) );
        CHECK( mapped.compute_area() == Approx( inverted ? 7.0 : 6.0 ) );
        CHECK( st.delay == Approx( ( carry_only ? 0.4 : 0.9 ) + ( inverted ? 0.1 : 0.0 ) ) );
      }
    }
  }
}

TEST_CASE( "Emap separates exact recovery from final dangling-cell cleanup", "[emap][emap_recovery]" )
{
  for ( auto price : { "6", "6.00025", "5.99975", "5.9995", "5.999" } )
  {
    auto lib = recovery_tech_library( recovery_library + "GATE xor3 " + price + " O=a^b^c; PIN * UNKNOWN 1 999 0.9 0 0.9 0\n" );
    for ( auto ela : { 0u, 1u } )
    {
      CAPTURE( price, ela );
      aig_network aig;
      auto a = aig.create_pi(), b = aig.create_pi(), c = aig.create_pi();
      auto const sum = full_adder( aig, a, b, c ).first;
      aig.create_po( sum );
      emap_params ps;
      ps.map_multioutput = true;
      ps.area_flow_rounds = 1;
      ps.ela_rounds = ela;
      emap_stats st;
      auto mapped = emap( aig, lib, ps, &st );
      check_recovery_mapping( aig, mapped, ps, st );
      bool const keep_fa = ela == 0 && std::stod( price ) >= 6.0 - 0.0005;
      CHECK( count_cells( mapped, "fa" ) == uint32_t( keep_fa ) );
      CHECK( count_cells( mapped, "xor3" ) == uint32_t( !keep_fa ) );
    }
  }
}

TEST_CASE( "Emap recovers a half adder whose ordinary sum uses carry", "[emap][emap_recovery]" )
{
  auto lib = recovery_tech_library(
      "GATE inv 1 O=!a; PIN * UNKNOWN 1 999 1 0 1 0\n"
      "GATE and2 4 O=a*b; PIN * UNKNOWN 1 999 4 0 4 0\n"
      "GATE nor2 1 O=!(a+b); PIN * UNKNOWN 1 999 0.1 0 0.1 0\n"
      "GATE ha 6 C=a*b; PIN * UNKNOWN 1 999 0.1 0 0.1 0\n"
      "GATE ha 6 S=a^b; PIN * UNKNOWN 1 999 0.3 0 0.3 0\n" );
  for ( bool indirect : { false, true } )
  {
    aig_network aig;
    auto a = aig.create_pi(), b = aig.create_pi();
    auto const carry = aig.create_and( a, b );
    auto const fanin = indirect ? aig.create_and( carry, a ) : carry;
    auto const sum = aig.create_nor( fanin, aig.create_nor( a, b ) );
    aig.create_and( carry, b ); // External fanout for tuple discovery, absent from the cover.
    aig.create_po( sum );
    emap_params ps;
    ps.map_multioutput = true;
    ps.area_flow_rounds = 3;
    // A single pattern gives every cut equal activity, allowing the sum trial to reference carry.
    ps.switching_activity_patterns = 1;
    for ( auto [ela, switching] : { std::pair{ 0u, 0u }, { 3u, 0u }, { 0u, 1u }, { 0u, 3u } } )
    {
      ps.ela_rounds = ela;
      ps.eswp_rounds = switching;
      for ( auto required : { 0.0, 3.0 } )
      {
        CAPTURE( indirect, ela, switching, required );
        ps.required_time = required;
        emap_stats st;
        auto mapped = emap( aig, lib, ps, &st );
        check_recovery_mapping( aig, mapped, ps, st );
        CHECK( count_cells( mapped, "ha" ) == uint32_t( required == 0 ) );
        CHECK( st.area == Approx( required == 0 ? 6.0 : 5.0 ) );
        CHECK( st.delay == Approx( required == 0 ? 0.3 : 1.2 ) );
      }
    }
  }
}

TEST_CASE( "Emap searches faster inverter-driven alternatives to a direct gate", "[emap][emap_recovery]" )
{
  tech_library_params tps;
  tps.load_minimum_size_only = false;
  for ( auto [both, separate] : { std::pair{ false, false }, { true, false }, { true, true } } )
  {
    auto lib = recovery_tech_library( fmt::format( R"(GATE inv 1 O=!a; PIN * UNKNOWN 1 999 0.1 0 0.1 0
GATE slow 0.5 O=a*b; PIN * UNKNOWN 1 999 1 0 1 0
GATE fast {} O=a*b; PIN * UNKNOWN 1 999 0.3 0 0.3 0
GATE direct {} O=!(a*b); PIN * UNKNOWN 1 999 0.39 0 0.39 0
GATE ha 6 C=!(a*b); PIN * UNKNOWN 1 999 0.35 0 0.35 0
GATE ha 6 S=a^b; PIN * UNKNOWN 1 999 0.3 0 0.3 0
)",
                                                   separate ? 10 : 1, separate ? 5 : 8 ),
                                      tps );
    aig_network aig;
    auto a = aig.create_pi(), b = aig.create_pi();
    auto carry = half_adder( aig, a, b ).second;
    aig.create_po( !carry );
    if ( both )
      aig.create_po( carry );
    for ( auto ela : { 0u, 1u } )
    {
      CAPTURE( both, separate, ela );
      emap_params ps;
      ps.map_multioutput = true;
      ps.area_flow_rounds = 1;
      ps.ela_rounds = ela;
      ps.required_times = { 0.405 };
      if ( both )
        ps.required_times.push_back( 1.05 );
      emap_stats st;
      auto mapped = emap( aig, lib, ps, &st );
      check_recovery_mapping( aig, mapped, ps, st );
      CHECK( count_cells( mapped, separate ? "slow" : "fast" ) == 1u );
      CHECK( count_cells( mapped, separate ? "direct" : "inv" ) == 1u );
      CHECK( mapped.num_gates() == 2u );
      CHECK( st.area == Approx( separate ? 5.5 : 2.0 ) );
      CHECK( st.delay == Approx( separate ? 1.0 : 0.4 ) );
    }
  }
}

TEST_CASE( "Emap preserves an attained deadline after an interleaved half-adder match", "[emap][emap_recovery][attained_deadline][flow_attained_deadline]" )
{
  auto lib = recovery_tech_library(
      "GATE inv 1.6 O=!a; PIN * UNKNOWN 1 999 0.9 0 0.9 0\n"
      "GATE nand 0.1 O=!(a*b); PIN * UNKNOWN 1 999 2.85 0 2.85 0\n"
      "GATE and2 3.1 O=a*b; PIN * UNKNOWN 1 999 2.1 0 2.1 0\n"
      "GATE xnor2 3.35 O=!(a^b); PIN * UNKNOWN 1 999 2.25 0 2.25 0\n"
      "GATE ha 2.35 C=!(a*b); PIN * UNKNOWN 1 999 0.75 0 0.75 0\n"
      "GATE ha 2.35 S=!(a^b); PIN * UNKNOWN 1 999 1.05 0 1.05 0\n" );

  emap_params ps;
  ps.map_multioutput = true;
  ps.area_oriented_mapping = true;
  ps.required_times = { 10.55 };
  ps.ela_rounds = ps.eswp_rounds = 0u;
  for ( auto rounds : { 1u, 2u } )
  {
    CAPTURE( rounds );
    aig_network aig;
    auto a = aig.create_pi();
    auto b = aig.create_pi();
    auto c = aig.create_pi();
    for ( auto i = 0u; i < 3u; ++i )
      aig.create_pi(); // Keep the source PI order used in tuple enumeration.
    auto neither = aig.create_and( !a, !c );
    auto side = aig.create_and( !neither, !b );
    auto both = aig.create_and( a, c );
    auto sum = aig.create_and( !neither, !both );
    auto shared = aig.create_and( side, sum );
    auto complement = aig.create_and( !side, !sum );
    aig.create_and( !shared, !complement ); // Participates in tuple discovery.
    aig.create_po( aig.create_and( !both, !shared ) );
    ps.area_flow_rounds = rounds;
    emap_stats st;
    auto mapped = emap( aig, lib, ps, &st );
    check_recovery_mapping( aig, mapped, ps, st );
  }
}

TEST_CASE( "Emap preserves both records of a half adder during a forward area round", "[emap][emap_recovery]" )
{
  auto lib = recovery_tech_library(
      "GATE inv 0.15 O=!a; PIN * UNKNOWN 1 999 0.2 0 0.2 0\n"
      "GATE nand 0.1 O=!(a*b); PIN * UNKNOWN 1 999 1 0 1 0\n"
      "GATE ha 0.8 C=!(a*b); PIN * UNKNOWN 1 999 2 0 2 0\n"
      "GATE ha 0.8 S=!(a^b); PIN * UNKNOWN 1 999 0.15 0 0.15 0\n" );
  aig_network aig;
  auto a = aig.create_pi(), b = aig.create_pi();
  auto carry = aig.create_and( a, b );
  auto left = aig.create_and( a, !carry );
  auto right = aig.create_and( b, !carry );
  aig.create_po( !left );
  aig.create_po( aig.create_nor( left, right ) );

  emap_params ps;
  ps.map_multioutput = true;
  ps.use_match_alternatives = false;
  ps.area_flow_rounds = 2u;
  ps.ela_rounds = 0u;
  ps.required_times = { 2.1, 1.0 };
  emap_stats st;
  auto mapped = emap( aig, lib, ps, &st );
  check_recovery_mapping( aig, mapped, ps, st );
  CHECK( count_cells( mapped, "ha" ) == 1u );
  CHECK( st.area == Approx( 1.05 ) );
}

TEST_CASE( "Emap keeps a physical pair coherent when the upper ordinary match is late", "[emap][emap_recovery]" )
{
  auto lib = recovery_tech_library(
      "GATE inv 0.6 O=!a; PIN * UNKNOWN 1 999 1.05 0 1.05 0\n"
      "GATE nand 5.1 O=!(a*b); PIN * UNKNOWN 1 999 1.8 0 1.8 0\n"
      "GATE and2 4.85 O=a*b; PIN * UNKNOWN 1 999 0.9 0 0.9 0\n"
      "GATE ha 3.35 C=!(a*b); PIN * UNKNOWN 1 999 2.25 0 2.25 0\n"
      "GATE ha 3.35 S=a^b; PIN * UNKNOWN 1 999 1.2 0 1.2 0\n" );
  aig_network aig;
  auto a = aig.create_pi(), b = aig.create_pi(), c = aig.create_pi(), d = aig.create_pi();
  auto const term = aig.create_and( !a, d );
  auto const carry = aig.create_and( !c, term );
  auto const neither = aig.create_and( c, !term );
  auto const sum = aig.create_and( !carry, !neither );
  auto const consumer = aig.create_and( !b, sum );
  aig.create_po( aig.create_and( !carry, !consumer ) );

  emap_params ps;
  ps.map_multioutput = true;
  ps.use_match_alternatives = false;
  ps.area_flow_rounds = 2u;
  ps.ela_rounds = ps.eswp_rounds = 0u;
  emap_stats st;
  auto mapped = emap( aig, lib, ps, &st );
  check_recovery_mapping( aig, mapped, ps, st );
}

TEST_CASE( "Emap neither charges nor emits an inactive ordinary phase", "[emap][emap_recovery]" )
{
  auto lib = recovery_tech_library(
      "GATE inv 3.35 O=!a; PIN * UNKNOWN 1 999 0.3 0 0.3 0\n"
      "GATE nand 2.1 O=!(a*b); PIN * UNKNOWN 1 999 2.7 0 2.7 0\n"
      "GATE nor 0.6 O=!(a+b); PIN * UNKNOWN 1 999 1.95 0 1.95 0\n"
      "GATE maj 0.6 O=a*b+a*c+b*c; PIN * UNKNOWN 1 999 1.35 0 1.35 0\n" );
  aig_network aig;
  auto a = aig.create_pi(), b = aig.create_pi(), c = aig.create_pi(), d = aig.create_pi(), e = aig.create_pi();
  auto const term = aig.create_and( !c, e );
  auto const left = aig.create_and( d, !term );
  auto const right = aig.create_and( !d, term );
  auto const side = aig.create_and( !a, !right );
  auto const root = aig.create_and( !left, !side );
  auto const x = aig.create_and( !a, !root );
  auto const y = aig.create_and( a, root );
  auto const z = aig.create_and( b, !y );
  aig.create_po( !aig.create_and( !x, !z ) );

  emap_params ps;
  ps.map_multioutput = true;
  ps.use_match_alternatives = true;
  ps.area_flow_rounds = ps.ela_rounds = 0u;
  ps.eswp_rounds = 1u;
  emap_stats st;
  auto mapped = emap( aig, lib, ps, &st );
  check_recovery_mapping( aig, mapped, ps, st );
  CHECK( st.area == Approx( 11.85 ) );
}

TEST_CASE( "Emap charges every competing half adder its full area", "[emap][emap_recovery]" )
{
  std::string const ordinary = R"(GATE inv 1 O=!a; PIN * UNKNOWN 1 999 0.1 0 0.1 0
GATE and2 2 O=a*b; PIN * UNKNOWN 1 999 0.1 0 0.1 0
GATE nor2 2 O=!(a+b); PIN * UNKNOWN 1 999 0.9 0 0.9 0
GATE xor2 3 O=a^b; PIN * UNKNOWN 1 999 0.2 0 0.2 0
)";
  auto ha = []( std::string const& name, double area, double carry, double sum ) {
    return fmt::format( "GATE {0} {1} C=a*b; PIN * UNKNOWN 1 999 {2} 0 {2} 0\n"
                        "GATE {0} {1} S=a^b; PIN * UNKNOWN 1 999 {3} 0 {3} 0\n",
                        name, area, carry, sum );
  };
  auto const small = ha( "small", 4, 0.1, 0.2 ), large = ha( "large", 6, 0.1, 0.2 );
  for ( auto const& cells : { small + large, large + small,
                               ha( "small", 4, 0.1, 0.2003 ) + ha( "large", 6, 0.1, 0.2003 ),
                               small + ha( "second", 4.0004, 0.09, 0.19 ) + ha( "third", 4.0008, 0.08, 0.18 ) } )
  {
    auto lib = recovery_tech_library( ordinary + cells );
    aig_network aig;
    auto a = aig.create_pi(), b = aig.create_pi();
    auto const both = aig.create_and( a, b ), neither = aig.create_and( !a, !b );
    aig.create_po( both );
    aig.create_po( aig.create_and( !both, !neither ) );
    emap_params ps;
    ps.map_multioutput = true;
    ps.use_match_alternatives = false;
    ps.area_flow_rounds = 0;
    ps.ela_rounds = 1;
    ps.required_time = 0.2; // A feasible incumbent can exceed this target by less than epsilon.
    emap_stats st;
    auto mapped = emap( aig, lib, ps, &st );
    check_recovery_mapping( aig, mapped, ps, st );
    CHECK( count_cells( mapped, "small" ) == 1u );
    CHECK( st.area == Approx( 4.0 ) );
  }
}

TEST_CASE( "Emap keeps the area-12 full-adder wiring over an area-13 polarity alternative", "[emap][emap_recovery]" )
{
  auto lib = recovery_tech_library( R"(GATE inv 1 O=!a; PIN * INV 1 999 0.9 0 0.9 0
GATE nand2 2 O=!(a*b); PIN * INV 1 999 1 0 1 0
GATE xor3 5 O=a^b^c; PIN * UNKNOWN 1 999 3 0 3 0
GATE maj3 3 O=a*b+a*c+b*c; PIN * UNKNOWN 1 999 2 0 2 0
GATE fa 6 C=a*b+a*c+b*c; PIN * UNKNOWN 1 999 2.1 0 2.1 0
GATE fa 6 S=a^b^c; PIN * UNKNOWN 1 999 3 0 3 0
)" );
  aig_network aig;
  auto a = aig.create_pi(), b = aig.create_pi(), c = aig.create_pi(), d = aig.create_pi(), e = aig.create_pi();
  auto const [sum, carry] = full_adder( aig, a, aig.create_and( b, c ), aig.create_and( d, e ) );
  aig.create_po( sum );
  aig.create_po( carry );

  emap_params ps;
  ps.map_multioutput = true;
  ps.use_match_alternatives = false;
  ps.area_flow_rounds = 0;
  ps.ela_rounds = 1;
  ps.required_time = 100;
  emap_stats st;
  auto mapped = emap( aig, lib, ps, &st );
  check_recovery_mapping( aig, mapped, ps, st );
  // The complemented wiring needs three inverters. Dropping the carry share would price it at 13 - 2.25.
  CHECK( st.area == Approx( 12.0 ) );
  CHECK( count_cells( mapped, "fa" ) == 1u );
  CHECK( count_cells( mapped, "nand2" ) == 2u );
  CHECK( count_cells( mapped, "inv" ) == 2u );
}

TEST_CASE( "Emap considers equal-cost polarities of the same full adder", "[emap][emap_recovery]" )
{
  auto lib = recovery_tech_library( R"(GATE inv 2.6 O=!a; PIN * UNKNOWN 1 999 1.65 0 1.65 0
GATE nor 5.85 O=!(a+b); PIN * UNKNOWN 1 999 0.9 0 0.9 0
GATE fa 2.85 C=a*b+a*c+b*c; PIN * UNKNOWN 1 999 0.3 0 0.3 0
GATE fa 2.85 S=a^b^c; PIN * UNKNOWN 1 999 2.1 0 2.1 0
)" );
  aig_network aig;
  auto a = aig.create_pi(), b = aig.create_pi(), c = aig.create_pi();
  auto const both = aig.create_and( a, c ), neither = aig.create_and( !a, !c );
  auto const different = aig.create_and( !both, !neither );
  auto const left = aig.create_and( !b, different ), right = aig.create_and( b, !different );
  aig.create_po( !aig.create_and( !left, !right ) );
  aig.create_po( aig.create_and( !both, !left ) );
  aig.create_po( !b ); // A shared input inverter changes the marginal cost of the two wirings.
  emap_params ps;
  ps.map_multioutput = true;
  ps.use_match_alternatives = false;
  ps.area_flow_rounds = 0;
  ps.ela_rounds = 1;
  ps.required_times = { 9.55, 2.30, 8.30 };
  emap_stats st;
  auto mapped = emap( aig, lib, ps, &st );
  auto const clocks = check_recovery_mapping( aig, mapped, ps, st );
  CHECK( clocks[1] == Approx( 1.95 ) );
  CHECK( st.area == Approx( 10.65 ) );
  CHECK( count_cells( mapped, "fa" ) == 1u );
}

TEST_CASE( "Emap carries initial percentage relaxation into the first area round", "[emap][emap_recovery]" )
{
  tech_library_params tps;
  tps.load_minimum_size_only = false;
  auto lib = recovery_tech_library( R"(GATE inv 1 O=!a; PIN * UNKNOWN 1 999 0.1 0 0.1 0
GATE fast_and 10 O=a*b; PIN * UNKNOWN 1 999 0.2 0 0.2 0
GATE slow_and 1 O=a*b; PIN * UNKNOWN 1 999 0.35 0 0.35 0
GATE nor 10 O=!(a+b); PIN * UNKNOWN 1 999 2 0 2 0
GATE fast_xor 10 O=a^b; PIN * UNKNOWN 1 999 0.2 0 0.2 0
GATE slow_xor 1 O=a^b; PIN * UNKNOWN 1 999 0.35 0 0.35 0
GATE ha 100 C=a*b; PIN * UNKNOWN 1 999 2 0 2 0
GATE ha 100 S=a^b; PIN * UNKNOWN 1 999 2 0 2 0
)", tps );
  for ( bool tuples : { false, true } )
    for ( double percentage : { 0., 100. } )
    {
      CAPTURE( tuples, percentage );
      aig_network aig;
      auto a = aig.create_pi(), b = aig.create_pi();
      auto const [sum, carry] = half_adder( aig, a, b );
      aig.create_po( sum );
      aig.create_po( carry );
      emap_params ps;
      ps.map_multioutput = tuples;
      ps.use_match_alternatives = false;
      ps.area_flow_rounds = 1;
      ps.ela_rounds = 0;
      ps.relax_required = percentage;
      emap_stats st;
      auto mapped = emap( aig, lib, ps, &st );
      check_recovery_mapping( aig, mapped, ps, st );
      CHECK( st.multioutput_gates == 0u );
      CHECK( st.area == Approx( percentage ? 2.0 : 20.0 ) );
      CHECK( st.delay == Approx( percentage ? 0.35 : 0.2 ) );
    }
}

TEST_CASE( "Emap can close a late scalar target with a different full-adder wiring", "[emap][emap_recovery]" )
{
  auto lib = recovery_tech_library( R"(GATE inv 2.35 O=!a; PIN * UNKNOWN 1 999 2.1 0 2.1 0
GATE and2 0.1 O=a*b; PIN * UNKNOWN 1 999 1.35 0 1.35 0
GATE fa 5.85 C=!(a*b+a*c+b*c); PIN * UNKNOWN 1 999 0.3 0 0.3 0
GATE fa 5.85 S=a^b^c; PIN * UNKNOWN 1 999 2.7 0 2.7 0
)" );
  aig_network aig;
  auto a = aig.create_pi(), b = aig.create_pi(), c = aig.create_pi(), d = aig.create_pi();
  auto const term = aig.create_and( !c, d );
  auto const left = aig.create_and( b, !term ), right = aig.create_and( !b, term );
  auto const equal = aig.create_and( !left, !right );
  auto const both = aig.create_and( a, equal ), neither = aig.create_and( !a, !equal );
  auto const different = aig.create_and( !both, !neither );
  auto const carry = aig.create_and( !left, !both );
  aig.create_po( aig.create_and( !different, carry ) );

  emap_params ps;
  ps.map_multioutput = true;
  ps.use_match_alternatives = false;
  ps.area_flow_rounds = 0;
  ps.ela_rounds = 1;
  ps.required_time = 9.29;
  emap_stats st;
  auto mapped = emap( aig, lib, ps, &st );
  auto const clocks = check_recovery_mapping( aig, mapped, ps, st );
  CHECK( clocks.front() == Approx( 7.5 ) );
}
