#include <catch.hpp>

#include <algorithm>
#include <array>
#include <sstream>
#include <vector>

#include <lorina/genlib.hpp>
#include <mockturtle/algorithms/emap.hpp>
#include <mockturtle/io/genlib_reader.hpp>

using namespace mockturtle;

TEST_CASE( "Emap reports the physical delay of a sum with reordered GENLIB inputs", "[emap][genlib_reader]" )
{
  std::istringstream input( R"(GATE inv 1.85 O=!a; PIN * UNKNOWN 1 999 0.6 0 0.6 0
GATE nor 3.35 O=!(a+b); PIN * UNKNOWN 1 999 2.85 0 2.85 0
GATE xor2 3.85 O=a^b; PIN * UNKNOWN 1 999 1.2 0 1.2 0
GATE xnor2 3.85 O=!(a^b); PIN * UNKNOWN 1 999 0.75 0 0.75 0
GATE ha 2.35 C=a*b; PIN * UNKNOWN 1 999 2.85 0 2.85 0
GATE ha 2.35 S=!(a^b);
PIN b UNKNOWN 1 999 0.61 0 0.61 0
PIN a UNKNOWN 1 999 0.30 0 0.30 0
)" );
  std::vector<gate> gates;
  REQUIRE( lorina::read_genlib( input, genlib_reader( gates ) ) == lorina::return_code::success );
  tech_library<3> lib( gates );
  aig_network aig;
  auto a = aig.create_pi(), b = aig.create_pi(), c = aig.create_pi();
  auto const carry = aig.create_and( a, c );
  auto const neither = aig.create_and( !a, !c );
  auto const sum = aig.create_and( !carry, !neither );
  aig.create_and( a, carry ); // Makes the other HA output discoverable.
  aig.create_po( aig.create_and( !b, sum ) );

  emap_params ps;
  ps.map_multioutput = ps.area_oriented_mapping = true;
  ps.use_match_alternatives = false;
  ps.area_flow_rounds = 1u;
  ps.ela_rounds = ps.eswp_rounds = 0u;
  ps.arrival_times = { 0.4, 0.8, 0.0 };
  emap_stats st;
  auto const mapped = emap( aig, lib, ps, &st );
  REQUIRE_FALSE( st.mapping_error );
  REQUIRE( mapped.num_pos() == 1u );

  std::vector<std::array<double, 2>> arrivals( mapped.size(), { 0.0, 0.0 } );
  mapped.foreach_pi( [&]( auto n, auto i ) { arrivals[n][0] = ps.arrival_times[i]; } );
  mapped.foreach_gate( [&]( auto n ) {
    REQUIRE( mapped.has_cell( n ) );
    auto const& outputs = mapped.get_cell( n ).gates;
    REQUIRE( outputs.size() == mapped.num_outputs( n ) );
    for ( auto p = 0u; p < outputs.size(); ++p )
    {
      auto const& pins = outputs[p].pins;
      REQUIRE( pins.size() == mapped.fanin_size( n ) );
      mapped.foreach_fanin( n, [&]( auto f, auto i ) {
        auto const& name = outputs.front().pins[i].name;
        auto arc = std::find_if( pins.begin(), pins.end(), [&]( auto const& pin ) { return pin.name == name; } );
        REQUIRE( arc != pins.end() );
        auto const fanin = arrivals[mapped.get_node( f )][mapped.get_output_pin( f )];
        arrivals[n][p] = std::max( arrivals[n][p], fanin + std::max( arc->rise_block_delay, arc->fall_block_delay ) );
      } );
    }
  } );
  auto const po = mapped.po_at( 0 );
  auto const physical = arrivals[mapped.get_node( po )][mapped.get_output_pin( po )];
  CHECK( st.delay == Approx( physical ) );
}

TEST_CASE( "Emap preserves an asymmetric output when its GENLIB PIN declarations are permuted", "[emap][genlib_reader]" )
{
  std::istringstream input( R"(GATE inv 1 O=!a; PIN * UNKNOWN 1 999 0.1 0 0.1 0
GATE maj 10 O=a*b+a*c+b*c; PIN * UNKNOWN 1 999 3 0 3 0
GATE mask 10 O=a*(b^c); PIN * UNKNOWN 1 999 3 0 3 0
GATE and2 2 O=a*b; PIN * UNKNOWN 1 999 0.4 0 0.4 0
GATE cell 1 C=a*b+a*c+b*c; PIN * UNKNOWN 1 999 0.2 0 0.2 0
GATE cell 1 S=a*(b^c);
PIN b UNKNOWN 1 999 0.25 0 0.25 0
PIN a UNKNOWN 1 999 0.20 0 0.20 0
PIN c UNKNOWN 1 999 0.15 0 0.15 0
)" );
  std::vector<gate> gates;
  REQUIRE( lorina::read_genlib( input, genlib_reader( gates ) ) == lorina::return_code::success );
  tech_library<3> lib( gates );
  klut_network ntk;
  auto a = ntk.create_pi(), b = ntk.create_pi(), c = ntk.create_pi();
  kitty::dynamic_truth_table mask( 3 );
  REQUIRE( kitty::create_from_formula( mask, "a*(b^c)", { "a", "b", "c" } ) );
  auto const lower = ntk.create_maj( a, b, c );
  auto const higher = ntk.create_node( { a, b, c }, mask );
  ntk.create_and( lower, a );
  ntk.create_po( higher );

  emap_params ps;
  ps.map_multioutput = ps.area_oriented_mapping = true;
  ps.area_flow_rounds = 0u;
  ps.ela_rounds = 1u;
  ps.required_times = { 0.3 };
  emap_stats st;
  auto const mapped = emap( ntk, lib, ps, &st );
  REQUIRE_FALSE( st.mapping_error );
  REQUIRE( mapped.num_pos() == 1u );
  REQUIRE( mapped.num_gates() == 1u );
  auto const po = mapped.po_at( 0 );
  auto const n = mapped.get_node( po );
  auto const& cell = mapped.get_cell( n );
  auto const& output = cell.gates.at( mapped.get_output_pin( po ) );
  REQUIRE( output.expression == "a*(b^c)" );

  // Evaluate the physical wires by port name for all eight input assignments.
  std::vector<unsigned> pi_words( mapped.size() );
  std::array<unsigned, 3> const words{ 0xaau, 0xccu, 0xf0u };
  mapped.foreach_pi( [&]( auto pi, auto i ) { pi_words[pi] = words[i]; } );
  std::array<unsigned, 3> ports{};
  mapped.foreach_fanin( n, [&]( auto f, auto i ) {
    REQUIRE( mapped.is_pi( mapped.get_node( f ) ) );
    auto const& pin = cell.gates.front().pins.at( i ).name;
    REQUIRE( ( pin == "a" || pin == "b" || pin == "c" ) );
    ports.at( pin.front() - 'a' ) = pi_words[mapped.get_node( f )];
  } );
  CHECK( ( ports[0] & ( ports[1] ^ ports[2] ) ) == 0x28u );
}
