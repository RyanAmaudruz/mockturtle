#include <catch.hpp>

#include <lorina/genlib.hpp>
#include <mockturtle/io/genlib_reader.hpp>

#include <algorithm>
#include <sstream>
#include <string>

TEST_CASE( "read genlib file", "[genlib_reader]" )
{
  using mockturtle::phase_type;

  std::vector<mockturtle::gate> gates;

  std::string const file{
      "GATE zero 0 O=CONST0;\n"
      "GATE one 0 O=CONST1;\n"
      "GATE inverter 1 O=!a; PIN * INV 1 999 1.0 1.0 1.0 1.0\n"
      "GATE buffer 2 O=a; PIN * NONINV 1 999 1.0 1.0 1.0 1.0\n"
      "GATE and 5 Y=a*b; PIN * NONINV 1 999 1.0 1.0 1.0 1.0\n"
      "GATE or 5 Y=n1+n2; PIN n1 NONINV 1 999 1.0 1.0 1.0 1.0; PIN n2 NONINV 1 999 0.98 1.0 0.98 1.0\n" };

  std::istringstream in( file );
  auto const result = lorina::read_genlib( in, mockturtle::genlib_reader( gates ) );
  CHECK( result == lorina::return_code::success );

  CHECK( gates.size() == 6u );
  CHECK( gates[0u].id == 0u );
  CHECK( gates[0u].name == "zero" );
  CHECK( gates[0u].expression == "CONST0" );
  CHECK( gates[0u].function._bits[0] == 0 );
  CHECK( gates[0u].num_vars == 0 );
  CHECK( gates[0u].area == 0.0 );
  CHECK( gates[0u].pins.empty() );
  CHECK( gates[0u].output_name == "O" );

  CHECK( gates[1u].id == 1u );
  CHECK( gates[1u].name == "one" );
  CHECK( gates[1u].expression == "CONST1" );
  CHECK( gates[1u].function._bits[0] == 1 );
  CHECK( gates[1u].num_vars == 0 );
  CHECK( gates[1u].area == 0.0 );
  CHECK( gates[1u].pins.empty() );
  CHECK( gates[1u].output_name == "O" );

  CHECK( gates[2u].id == 2u );
  CHECK( gates[2u].name == "inverter" );
  CHECK( gates[2u].expression == "!a" );
  CHECK( gates[2u].function._bits[0] == 1 );
  CHECK( gates[2u].num_vars == 1 );
  CHECK( gates[2u].area == 1.0 );
  CHECK( gates[2u].pins.size() == 1 );
  CHECK( gates[2u].pins[0u].name == "a" );
  CHECK( gates[2u].pins[0u].phase == phase_type::INV );
  CHECK( gates[2u].pins[0u].input_load == 1.0 );
  CHECK( gates[2u].pins[0u].max_load == 999.0 );
  CHECK( gates[2u].pins[0u].rise_block_delay == 1.0 );
  CHECK( gates[2u].pins[0u].rise_fanout_delay == 1.0 );
  CHECK( gates[2u].pins[0u].rise_block_delay == 1.0 );
  CHECK( gates[2u].pins[0u].rise_fanout_delay == 1.0 );
  CHECK( gates[2u].output_name == "O" );

  CHECK( gates[3u].id == 3u );
  CHECK( gates[3u].name == "buffer" );
  CHECK( gates[3u].expression == "a" );
  CHECK( gates[3u].function._bits[0] == 2 );
  CHECK( gates[3u].num_vars == 1 );
  CHECK( gates[3u].area == 2.0 );
  CHECK( gates[3u].pins.size() == 1 );
  CHECK( gates[3u].pins[0u].name == "a" );
  CHECK( gates[3u].pins[0u].phase == phase_type::NONINV );
  CHECK( gates[3u].pins[0u].input_load == 1.0 );
  CHECK( gates[3u].pins[0u].max_load == 999.0 );
  CHECK( gates[3u].pins[0u].rise_block_delay == 1.0 );
  CHECK( gates[3u].pins[0u].rise_fanout_delay == 1.0 );
  CHECK( gates[3u].pins[0u].rise_block_delay == 1.0 );
  CHECK( gates[3u].pins[0u].rise_fanout_delay == 1.0 );
  CHECK( gates[3u].output_name == "O" );

  CHECK( gates[4u].id == 4u );
  CHECK( gates[4u].name == "and" );
  CHECK( gates[4u].expression == "a*b" );
  CHECK( gates[4u].function._bits[0] == 8 );
  CHECK( gates[4u].num_vars == 2 );
  CHECK( gates[4u].area == 5.0 );
  CHECK( gates[4u].pins.size() == 2 );
  CHECK( gates[4u].pins[0u].name == "a" );
  CHECK( gates[4u].pins[0u].phase == phase_type::NONINV );
  CHECK( gates[4u].pins[0u].input_load == 1.0 );
  CHECK( gates[4u].pins[0u].max_load == 999.0 );
  CHECK( gates[4u].pins[0u].rise_block_delay == 1.0 );
  CHECK( gates[4u].pins[0u].rise_fanout_delay == 1.0 );
  CHECK( gates[4u].pins[0u].rise_block_delay == 1.0 );
  CHECK( gates[4u].pins[0u].rise_fanout_delay == 1.0 );
  CHECK( gates[4u].pins[1u].name == "b" );
  CHECK( gates[4u].pins[1u].phase == phase_type::NONINV );
  CHECK( gates[4u].pins[1u].input_load == 1.0 );
  CHECK( gates[4u].pins[1u].max_load == 999.0 );
  CHECK( gates[4u].pins[1u].rise_block_delay == 1.0 );
  CHECK( gates[4u].pins[1u].rise_fanout_delay == 1.0 );
  CHECK( gates[4u].pins[1u].rise_block_delay == 1.0 );
  CHECK( gates[4u].pins[1u].rise_fanout_delay == 1.0 );
  CHECK( gates[4u].output_name == "Y" );

  CHECK( gates[5u].id == 5u );
  CHECK( gates[5u].name == "or" );
  CHECK( gates[5u].expression == "n1+n2" );
  CHECK( gates[5u].function._bits[0] == 0xe );
  CHECK( gates[5u].num_vars == 2 );
  CHECK( gates[5u].area == 5.0 );
  CHECK( gates[5u].pins.size() == 2 );
  CHECK( gates[5u].pins[0u].name == "n1" );
  CHECK( gates[5u].pins[0u].phase == phase_type::NONINV );
  CHECK( gates[5u].pins[0u].input_load == 1.0 );
  CHECK( gates[5u].pins[0u].max_load == 999.0 );
  CHECK( gates[5u].pins[0u].rise_block_delay == 1.0 );
  CHECK( gates[5u].pins[0u].rise_fanout_delay == 1.0 );
  CHECK( gates[5u].pins[0u].rise_block_delay == 1.0 );
  CHECK( gates[5u].pins[0u].rise_fanout_delay == 1.0 );
  CHECK( gates[5u].pins[1u].name == "n2" );
  CHECK( gates[5u].pins[1u].phase == phase_type::NONINV );
  CHECK( gates[5u].pins[1u].input_load == 1.0 );
  CHECK( gates[5u].pins[1u].max_load == 999.0 );
  CHECK( gates[5u].pins[1u].rise_block_delay == 0.98 );
  CHECK( gates[5u].pins[1u].rise_fanout_delay == 1.0 );
  CHECK( gates[5u].pins[1u].rise_block_delay == 0.98 );
  CHECK( gates[5u].pins[1u].rise_fanout_delay == 1.0 );
  CHECK( gates[5u].output_name == "Y" );
}

TEST_CASE( "skip gate with invalid formula", "[genlib_reader]" )
{
  std::vector<mockturtle::gate> gates;
  std::string const file{
      "GATE or 5 Y=(n1+n2; PIN n1 NONINV 1 999 1.0 1.0 1.0 1.0; PIN n2 NONINV 1 999 0.98 1.0 0.98 1.0\n" };

  std::istringstream in( file );
  auto const result = lorina::read_genlib( in, mockturtle::genlib_reader( gates ) );
  CHECK( result == lorina::return_code::success );

  CHECK( gates.size() == 0u );
}

TEST_CASE( "GENLIB preserves the physical input names across outputs", "[genlib_reader]" )
{
  std::vector<mockturtle::gate> gates;
  std::istringstream first( "GATE cell 1 C=a*b+a*c+b*c; PIN * UNKNOWN 1 999 1 0 1 0\n" );
  std::istringstream next( "GATE cell 1 S=a*(b^c);\n"
                           "PIN b UNKNOWN 1 999 2 0 2 0\n"
                           "PIN a UNKNOWN 1 999 3 0 3 0\n"
                           "PIN c UNKNOWN 1 999 4 0 4 0\n" );
  REQUIRE( lorina::read_genlib( first, mockturtle::genlib_reader( gates ) ) == lorina::return_code::success );
  REQUIRE( lorina::read_genlib( next, mockturtle::genlib_reader( gates ) ) == lorina::return_code::success );
  REQUIRE( gates.size() == 2u );
  REQUIRE( gates[1].pins.size() == 3u );
  CHECK( gates[1].pins[0].name == "a" );
  CHECK( gates[1].pins[0].rise_block_delay == 3.0 );
  CHECK( gates[1].pins[1].name == "b" );
  CHECK( gates[1].pins[1].rise_block_delay == 2.0 );
  for ( unsigned x = 0; x < 8; ++x )
    CHECK( kitty::get_bit( gates[1].function, x ) == ( ( x & 1 ) && ( ( ( x >> 1 ) ^ ( x >> 2 ) ) & 1 ) ) );
}

TEST_CASE( "GENLIB keeps asymmetric timing arcs on the shared physical input", "[genlib_reader]" )
{
  std::istringstream input( "GATE ha 2.35 C=a*b; PIN * UNKNOWN 1 999 2.85 0 2.85 0\n"
                            "GATE ha 2.35 S=!(a^b);\n"
                            "PIN b UNKNOWN 1 999 0.61 0 0.61 0\n"
                            "PIN a UNKNOWN 1 999 0.30 0 0.30 0\n" );
  std::vector<mockturtle::gate> gates;
  REQUIRE( lorina::read_genlib( input, mockturtle::genlib_reader( gates ) ) == lorina::return_code::success );
  REQUIRE( gates.size() == 2u );
  REQUIRE( gates[0].pins.size() == 2u );
  REQUIRE( gates[1].pins.size() == 2u );
  REQUIRE( gates[0].pins[0].name == "a" );
  REQUIRE( gates[0].pins[1].name == "b" );

  // The physical fanins arrive at 0.0 on a and 0.4 on b, in the first output's order.
  auto const& sum = gates[1].pins;
  CHECK( std::max( sum[0].rise_block_delay, 0.4 + sum[1].rise_block_delay ) == Approx( 1.01 ) );
}

TEST_CASE( "GENLIB reader follows the current contents of its gate vector", "[genlib_reader]" )
{
  std::vector<mockturtle::gate> gates;
  mockturtle::genlib_reader reader( gates );
  auto read = [&]( std::string const& text ) {
    std::istringstream input( text );
    REQUIRE( lorina::read_genlib( input, reader ) == lorina::return_code::success );
  };
  std::string const both = "GATE cell 1 C=a*b; PIN * UNKNOWN 1 999 1 0 1 0\n";
  std::string const mask = "GATE cell 1 S=a*!b;\n"
                           "PIN b INV 2 999 3 4 5 6\n"
                           "PIN a NONINV 1 999 7 8 9 10\n";
  read( both );
  SECTION( "clearing preserves vector capacity" )
  {
    gates.clear();
  }
  SECTION( "released storage and reversed output declarations" )
  {
    std::vector<mockturtle::gate>().swap( gates );
  }
  SECTION( "a different cell replaces the old first record at the same index" )
  {
    read( "GATE other 1 O=a+b; PIN * UNKNOWN 1 999 1 0 1 0\n" );
    gates = { gates.back() };
  }
  read( mask ); // This is now the first output of cell, with physical order b,a.
  read( both );
  auto const& s = gates[gates.size() - 2];
  REQUIRE( s.pins.size() == 2u );
  CHECK( s.output_name == "S" );
  CHECK( s.function._bits[0] == 0x4u );
  CHECK( s.pins[0].name == "b" );
  CHECK( s.pins[0].phase == mockturtle::phase_type::INV );
  CHECK( s.pins[0].rise_block_delay == 3 );
  CHECK( s.pins[0].fall_fanout_delay == 6 );
  CHECK( s.pins[1].name == "a" );
  CHECK( s.pins[1].fall_block_delay == 9 );
  auto const& c = gates.back();
  REQUIRE( c.pins.size() == 2u );
  CHECK( c.output_name == "C" );
  CHECK( c.function._bits[0] == 0x8u );
  CHECK( c.pins[0].name == "b" );
  CHECK( c.pins[1].name == "a" );
}
