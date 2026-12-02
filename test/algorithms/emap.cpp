#include <catch.hpp>

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <iterator>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include <fmt/format.h>
#include <kitty/print.hpp>
#include <lorina/genlib.hpp>
#include <lorina/super.hpp>
#include <mockturtle/algorithms/emap.hpp>
#include <mockturtle/algorithms/simulation.hpp>
#include <mockturtle/generators/arithmetic.hpp>
#include <mockturtle/io/genlib_reader.hpp>
#include <mockturtle/io/super_reader.hpp>
#include <mockturtle/io/write_verilog.hpp>
#include <mockturtle/networks/aig.hpp>
#include <mockturtle/networks/block.hpp>
#include <mockturtle/networks/klut.hpp>
#include <mockturtle/utils/tech_library.hpp>
#include <mockturtle/views/binding_view.hpp>
#include <mockturtle/views/cell_view.hpp>
#include <mockturtle/views/dont_touch_view.hpp>
#include <mockturtle/views/topo_view.hpp>

using namespace mockturtle;

std::string const test_library = "GATE   inv1    1 O=!a;            PIN * INV 1 999 0.9 0.3 0.9 0.3\n"
                                 "GATE   inv2    2 O=!a;            PIN * INV 2 999 1.0 0.1 1.0 0.1\n"
                                 "GATE   nand2   2 O=!(a*b);        PIN * INV 1 999 1.0 0.2 1.0 0.2\n"
                                 "GATE   and2    3 O=a*b;           PIN * INV 1 999 1.7 0.2 1.7 0.2\n"
                                 "GATE   xor2    4 O=a^b;           PIN * UNKNOWN 2 999 1.9 0.5 1.9 0.5\n"
                                 "GATE   mig3    3 O=a*b+a*c+b*c;   PIN * INV 1 999 2.0 0.2 2.0 0.2\n"
                                 "GATE   xor3    5 O=a^b^c;         PIN * UNKNOWN 2 999 3.0 0.5 3.0 0.5\n"
                                 "GATE   buf     2 O=a;             PIN * NONINV 1 999 1.0 0.0 1.0 0.0\n"
                                 "GATE   zero    0 O=CONST0;\n"
                                 "GATE   one     0 O=CONST1;\n"
                                 "GATE   ha      5 C=a*b;           PIN * INV 1 999 1.7 0.4 1.7 0.4\n"
                                 "GATE   ha      5 S=!a*b+a*!b;     PIN * INV 1 999 2.1 0.4 2.1 0.4\n"
                                 "GATE   fa      6 C=a*b+a*c+b*c;   PIN * INV 1 999 2.1 0.4 2.1 0.4\n"
                                 "GATE   fa      6 S=a^b^c;         PIN * INV 1 999 3.0 0.4 3.0 0.4";

std::string const large_library = "GATE   inv1    1 O=!a;            PIN * INV 1 999 0.9 0.3 0.9 0.3\n"
                                  "GATE   inv2    2 O=!a;            PIN * INV 2 999 1.0 0.1 1.0 0.1\n"
                                  "GATE   nand2   2 O=!(a*b);        PIN * INV 1 999 1.0 0.2 1.0 0.2\n"
                                  "GATE   xor2    5 O=a^b;           PIN * UNKNOWN 2 999 1.9 0.5 1.9 0.5\n"
                                  "GATE   mig3    3 O=a*b+a*c+b*c;   PIN * INV 1 999 2.0 0.2 2.0 0.2\n"
                                  "GATE   buf     2 O=a;             PIN * NONINV 1 999 1.0 0.0 1.0 0.0\n"
                                  "GATE   zero    0 O=CONST0;\n"
                                  "GATE   one     0 O=CONST1;\n"
                                  "GATE   nand8   8 O=!(a*b*c*d*e*f*g*h);   PIN * INV 1 999 4.0 0.2 4.0 0.2\n";

std::string const super_library = "test.genlib\n"
                                  "3\n"
                                  "2\n"
                                  "6\n"
                                  "* nand2 1 0\n"
                                  "inv1 3\n"
                                  "* nand2 2 4\n"
                                  "\0";

TEST_CASE( "Emap on MAJ3", "[emap]" )
{
  std::vector<gate> gates;

  std::istringstream in( test_library );
  auto result = lorina::read_genlib( in, genlib_reader( gates ) );
  CHECK( result == lorina::return_code::success );

  tech_library<3> lib( gates );

  aig_network aig;
  const auto a = aig.create_pi();
  const auto b = aig.create_pi();
  const auto c = aig.create_pi();

  const auto f = aig.create_maj( a, b, c );
  aig.create_po( f );

  emap_params ps;
  emap_stats st;
  binding_view<klut_network> luts = emap_klut( aig, lib, ps, &st );

  CHECK( luts.size() == 6u );
  CHECK( luts.num_pis() == 3u );
  CHECK( luts.num_pos() == 1u );
  CHECK( luts.num_gates() == 1u );
  CHECK( st.area == 3.0f );
  CHECK( st.delay == 2.0f );
}

TEST_CASE( "Emap on bad MAJ3 and constant output", "[emap]" )
{
  std::vector<gate> gates;

  std::istringstream in( test_library );
  auto result = lorina::read_genlib( in, genlib_reader( gates ) );
  CHECK( result == lorina::return_code::success );

  tech_library<3> lib( gates );

  aig_network aig;
  const auto a = aig.create_pi();
  const auto b = aig.create_pi();
  const auto c = aig.create_pi();

  const auto f = aig.create_maj( a, aig.create_maj( a, b, c ), c );
  aig.create_po( f );
  aig.create_po( aig.get_constant( true ) );

  emap_params ps;
  emap_stats st;
  binding_view<klut_network> luts = emap_klut( aig, lib, ps, &st );

  CHECK( luts.size() == 6u );
  CHECK( luts.num_pis() == 3u );
  CHECK( luts.num_pos() == 2u );
  CHECK( luts.num_gates() == 1u );
  CHECK( st.area == 3.0f );
  CHECK( st.delay == 2.0f );
}

TEST_CASE( "Emap on full adder 1", "[emap]" )
{
  std::vector<gate> gates;

  std::istringstream in( test_library );
  auto result = lorina::read_genlib( in, genlib_reader( gates ) );
  CHECK( result == lorina::return_code::success );

  tech_library<3> lib( gates );

  aig_network aig;
  const auto a = aig.create_pi();
  const auto b = aig.create_pi();
  const auto c = aig.create_pi();

  const auto [sum, carry] = full_adder( aig, a, b, c );
  aig.create_po( sum );
  aig.create_po( carry );

  emap_params ps;
  emap_stats st;
  binding_view<klut_network> luts = emap_klut( aig, lib, ps, &st );

  const float eps{ 0.005f };

  CHECK( luts.size() == 7u );
  CHECK( luts.num_pis() == 3u );
  CHECK( luts.num_pos() == 2u );
  CHECK( luts.num_gates() == 2u );
  CHECK( st.area > 8.0f - eps );
  CHECK( st.area < 8.0f + eps );
  CHECK( st.delay > 3.0f - eps );
  CHECK( st.delay < 3.0f + eps );
}

TEST_CASE( "Emap on full adder 2", "[emap]" )
{
  std::vector<gate> gates;

  std::istringstream in( test_library );
  auto result = lorina::read_genlib( in, genlib_reader( gates ) );
  CHECK( result == lorina::return_code::success );

  tech_library<3, classification_type::p_configurations> lib( gates );

  aig_network aig;
  const auto a = aig.create_pi();
  const auto b = aig.create_pi();
  const auto c = aig.create_pi();

  const auto [sum, carry] = full_adder( aig, a, b, c );
  aig.create_po( sum );
  aig.create_po( carry );

  emap_params ps;
  ps.cut_enumeration_ps.minimize_truth_table = false;
  ps.ela_rounds = 1;
  ps.eswp_rounds = 2;
  emap_stats st;
  binding_view<klut_network> luts = emap_klut( aig, lib, ps, &st );

  const float eps{ 0.005f };

  CHECK( luts.size() == 7u );
  CHECK( luts.num_pis() == 3u );
  CHECK( luts.num_pos() == 2u );
  CHECK( luts.num_gates() == 2u );
  CHECK( st.area > 8.0f - eps );
  CHECK( st.area < 8.0f + eps );
  CHECK( st.delay > 3.0f - eps );
  CHECK( st.delay < 3.0f + eps );
}

TEST_CASE( "Emap on full adder 1 with cells", "[emap]" )
{
  std::vector<gate> gates;

  std::istringstream in( test_library );
  auto result = lorina::read_genlib( in, genlib_reader( gates ) );
  CHECK( result == lorina::return_code::success );

  tech_library<3> lib( gates );

  aig_network aig;
  const auto a = aig.create_pi();
  const auto b = aig.create_pi();
  const auto c = aig.create_pi();

  const auto [sum, carry] = full_adder( aig, a, b, c );
  aig.create_po( sum );
  aig.create_po( carry );

  emap_params ps;
  emap_stats st;
  cell_view<block_network> luts = emap( aig, lib, ps, &st );

  const float eps{ 0.005f };

  CHECK( luts.size() == 7u );
  CHECK( luts.num_pis() == 3u );
  CHECK( luts.num_pos() == 2u );
  CHECK( luts.num_gates() == 2u );
  CHECK( st.area > 8.0f - eps );
  CHECK( st.area < 8.0f + eps );
  CHECK( st.delay > 3.0f - eps );
  CHECK( st.delay < 3.0f + eps );
}

TEST_CASE( "Emap on full adder 2 with cells", "[emap]" )
{
  std::vector<gate> gates;

  std::istringstream in( test_library );
  auto result = lorina::read_genlib( in, genlib_reader( gates ) );
  CHECK( result == lorina::return_code::success );

  tech_library<3, classification_type::p_configurations> lib( gates );

  aig_network aig;
  const auto a = aig.create_pi();
  const auto b = aig.create_pi();
  const auto c = aig.create_pi();

  const auto [sum, carry] = full_adder( aig, a, b, c );
  aig.create_po( sum );
  aig.create_po( carry );

  emap_params ps;
  ps.cut_enumeration_ps.minimize_truth_table = false;
  ps.ela_rounds = 1;
  ps.eswp_rounds = 2;
  emap_stats st;
  cell_view<block_network> luts = emap( aig, lib, ps, &st );

  const float eps{ 0.005f };

  CHECK( luts.size() == 7u );
  CHECK( luts.num_pis() == 3u );
  CHECK( luts.num_pos() == 2u );
  CHECK( luts.num_gates() == 2u );
  CHECK( st.area > 8.0f - eps );
  CHECK( st.area < 8.0f + eps );
  CHECK( st.delay > 3.0f - eps );
  CHECK( st.delay < 3.0f + eps );
}

TEST_CASE( "Emap on ripple carry adder with multi-output gates", "[emap]" )
{
  std::vector<gate> gates;

  std::istringstream in( test_library );
  auto result = lorina::read_genlib( in, genlib_reader( gates ) );
  CHECK( result == lorina::return_code::success );

  tech_library_params tps;
  tps.load_multioutput_gates_single = false;
  tech_library<3, classification_type::p_configurations> lib( gates, tps );

  aig_network aig;
  
  std::vector<aig_network::signal> a( 8 ), b( 8 );
  std::generate( a.begin(), a.end(), [&aig]() { return aig.create_pi(); } );
  std::generate( b.begin(), b.end(), [&aig]() { return aig.create_pi(); } );
  auto carry = aig.get_constant( false );

  carry_ripple_adder_inplace( aig, a, b, carry );

  std::for_each( a.begin(), a.end(), [&]( auto f ) { aig.create_po( f ); } );
  aig.create_po( carry );

  emap_params ps;
  ps.map_multioutput = true;
  ps.area_oriented_mapping = true;
  emap_stats st;
  binding_view<klut_network> luts = emap_klut( aig, lib, ps, &st );

  const float eps{ 0.005f };

  CHECK( luts.size() == 34u );
  CHECK( luts.num_pis() == 16u );
  CHECK( luts.num_pos() == 9u );
  CHECK( luts.num_gates() == 16u );
  CHECK( st.area > 47.0f - eps );
  CHECK( st.area < 47.0f + eps );
  CHECK( st.delay > 17.3f - eps );
  CHECK( st.delay < 17.3f + eps );
  CHECK( st.multioutput_gates == 8 );
}

TEST_CASE( "Emap on ripple carry adder with multi-output cells", "[emap]" )
{
  std::vector<gate> gates;

  std::istringstream in( test_library );
  auto result = lorina::read_genlib( in, genlib_reader( gates ) );
  CHECK( result == lorina::return_code::success );

  tech_library_params tps;
  tps.load_multioutput_gates_single = false;
  tech_library<3, classification_type::p_configurations> lib( gates, tps );

  aig_network aig;
  
  std::vector<aig_network::signal> a( 8 ), b( 8 );
  std::generate( a.begin(), a.end(), [&aig]() { return aig.create_pi(); } );
  std::generate( b.begin(), b.end(), [&aig]() { return aig.create_pi(); } );
  auto carry = aig.get_constant( false );

  carry_ripple_adder_inplace( aig, a, b, carry );

  std::for_each( a.begin(), a.end(), [&]( auto f ) { aig.create_po( f ); } );
  aig.create_po( carry );

  emap_params ps;
  ps.map_multioutput = true;
  ps.area_oriented_mapping = true;
  emap_stats st;
  cell_view<block_network> luts = emap( aig, lib, ps, &st );

  const float eps{ 0.005f };

  CHECK( luts.size() == 26u );
  CHECK( luts.num_pis() == 16u );
  CHECK( luts.num_pos() == 9u );
  CHECK( luts.num_gates() == 8u );
  CHECK( st.area > 47.0f - eps );
  CHECK( st.area < 47.0f + eps );
  CHECK( st.delay > 17.3f - eps );
  CHECK( st.delay < 17.3f + eps );
  CHECK( st.multioutput_gates == 8 );
}

TEST_CASE( "Emap on multiplier with multi-output gates", "[emap]" )
{
  std::vector<gate> gates;

  std::istringstream in( test_library );
  auto result = lorina::read_genlib( in, genlib_reader( gates ) );
  CHECK( result == lorina::return_code::success );

  tech_library_params tps;
  tps.load_minimum_size_only = false;
  tps.load_multioutput_gates_single = true;
  tech_library<3> lib( gates, tps );

  aig_network aig;

  std::vector<typename aig_network::signal> a( 8 ), b( 8 );
  std::generate( a.begin(), a.end(), [&aig]() { return aig.create_pi(); } );
  std::generate( b.begin(), b.end(), [&aig]() { return aig.create_pi(); } );

  for ( auto const& o : carry_ripple_multiplier( aig, a, b ) )
  {
    aig.create_po( o );
  }

  CHECK( aig.num_pis() == 16 );
  CHECK( aig.num_pos() == 16 );

  emap_params ps;
  ps.map_multioutput = true;
  emap_stats st;
  binding_view<klut_network> luts = emap_klut( aig, lib, ps, &st );

  const float eps{ 0.005f };

  default_simulator<kitty::dynamic_truth_table> sim( aig.num_pis() );
  CHECK( simulate<kitty::dynamic_truth_table>( luts, sim ) == simulate<kitty::dynamic_truth_table>( aig, sim ) );
  CHECK( luts.size() == 234u );
  CHECK( luts.num_pis() == 16u );
  CHECK( luts.num_pos() == 16u );
  CHECK( luts.num_gates() == 216u );
  CHECK( st.area > 594.0f - eps );
  CHECK( st.area < 594.0f + eps );
  CHECK( st.delay > 33.60f - eps );
  CHECK( st.delay < 33.60f + eps );
  CHECK( st.multioutput_gates == 36 );
}

TEST_CASE( "Emap with inverters", "[emap]" )
{
  std::vector<gate> gates;

  std::istringstream in( test_library );
  auto result = lorina::read_genlib( in, genlib_reader( gates ) );
  CHECK( result == lorina::return_code::success );

  tech_library<3> lib( gates );

  aig_network aig;
  const auto a = aig.create_pi();
  const auto b = aig.create_pi();
  const auto c = aig.create_pi();

  const auto f1 = aig.create_and( !a, b );
  const auto f2 = aig.create_and( f1, !c );

  aig.create_po( f2 );

  emap_params ps;
  emap_stats st;
  binding_view<klut_network> luts = emap_klut( aig, lib, ps, &st );

  const float eps{ 0.005f };

  CHECK( luts.size() == 9u );
  CHECK( luts.num_pis() == 3u );
  CHECK( luts.num_pos() == 1u );
  CHECK( luts.num_gates() == 4u );
  CHECK( st.area > 8.0f - eps );
  CHECK( st.area < 8.0f + eps );
  CHECK( st.delay > 4.3f - eps );
  CHECK( st.delay < 4.3f + eps );
}

TEST_CASE( "Emap with inverters minimization", "[emap]" )
{
  std::vector<gate> gates;

  std::istringstream in( test_library );
  auto result = lorina::read_genlib( in, genlib_reader( gates ) );
  CHECK( result == lorina::return_code::success );

  tech_library<3> lib( gates );

  aig_network aig;
  const auto a = aig.create_pi();
  const auto b = aig.create_pi();
  const auto c = aig.create_pi();

  const auto f = aig.create_maj( !a, !b, !c );
  aig.create_po( f );

  emap_params ps;
  emap_stats st;
  binding_view<klut_network> luts = emap_klut( aig, lib, ps, &st );

  const float eps{ 0.005f };

  CHECK( luts.size() == 7u );
  CHECK( luts.num_pis() == 3u );
  CHECK( luts.num_pos() == 1u );
  CHECK( luts.num_gates() == 2u );
  CHECK( st.area > 4.0f - eps );
  CHECK( st.area < 4.0f + eps );
  CHECK( st.delay > 2.9f - eps );
  CHECK( st.delay < 2.9f + eps );
}

TEST_CASE( "Emap on buffer and constant outputs", "[emap]" )
{
  std::vector<gate> gates;

  std::istringstream in( test_library );
  auto result = lorina::read_genlib( in, genlib_reader( gates ) );
  CHECK( result == lorina::return_code::success );

  tech_library<3, classification_type::np_configurations> lib( gates );

  aig_network aig;
  const auto a = aig.create_pi();
  const auto b = aig.create_pi();
  const auto c = aig.create_pi();
  const auto d = aig.create_pi();

  const auto n5 = aig.create_and( a, d );
  const auto n6 = aig.create_and( a, !c );
  const auto n7 = aig.create_and( !c, n5 );
  const auto n8 = aig.create_and( c, n6 );
  const auto n9 = aig.create_and( !n6, n7 );
  const auto n10 = aig.create_and( n7, n8 );
  const auto n11 = aig.create_and( a, n10 );
  const auto n12 = aig.create_and( !d, n11 );
  const auto n13 = aig.create_and( !d, !n7 );
  const auto n14 = aig.create_and( !n6, !n7 );

  aig.create_po( aig.get_constant( true ) );
  aig.create_po( b );
  aig.create_po( n9 );
  aig.create_po( n12 );
  aig.create_po( !n13 );
  aig.create_po( n14 );

  emap_params ps;
  emap_stats st;
  binding_view<klut_network> luts = emap_klut( aig, lib, ps, &st );

  const float eps{ 0.005f };

  CHECK( luts.size() == 10u );
  CHECK( luts.num_pis() == 4u );
  CHECK( luts.num_pos() == 6u );
  CHECK( luts.num_gates() == 4u );
  CHECK( st.area > 7.0f - eps );
  CHECK( st.area < 7.0f + eps );
  CHECK( st.delay > 1.9f - eps );
  CHECK( st.delay < 1.9f + eps );
}

TEST_CASE( "Emap with boolean matching", "[emap]" )
{
  std::vector<gate> gates;

  std::istringstream in( large_library );
  auto result = lorina::read_genlib( in, genlib_reader( gates ) );
  CHECK( result == lorina::return_code::success );

  tech_library<8> lib( gates );

  aig_network aig;
  const auto a = aig.create_pi();
  const auto b = aig.create_pi();
  const auto c = aig.create_pi();
  const auto d = aig.create_pi();
  const auto e = aig.create_pi();
  const auto f = aig.create_pi();
  const auto g = aig.create_pi();
  const auto h = aig.create_pi();

  const auto f1 = aig.create_and( !a, b );
  const auto f2 = aig.create_and( f1, !c );
  const auto f3 = aig.create_and( d, e );
  const auto f4 = aig.create_and( f, !g );
  const auto f5 = aig.create_and( f4, h );
  const auto f6 = aig.create_and( f2, f3 );
  const auto f7 = aig.create_and( f5, f6 );

  aig.create_po( f7 );

  emap_params ps;
  ps.matching_mode = emap_params::boolean;
  emap_stats st;
  cell_view<block_network> ntk = emap<8>( aig, lib, ps, &st );

  const float eps{ 0.005f };

  CHECK( ntk.size() == 27u );
  CHECK( ntk.num_pis() == 8u );
  CHECK( ntk.num_pos() == 1u );
  CHECK( ntk.num_gates() == 17u );
  CHECK( st.area > 24.0f - eps );
  CHECK( st.area < 24.0f + eps );
  CHECK( st.delay > 8.5f - eps );
  CHECK( st.delay < 8.5f + eps );
}

TEST_CASE( "Emap with structural matching", "[emap]" )
{
  std::vector<gate> gates;

  std::istringstream in( large_library );
  auto result = lorina::read_genlib( in, genlib_reader( gates ) );
  CHECK( result == lorina::return_code::success );

  tech_library<8> lib( gates );

  aig_network aig;
  const auto a = aig.create_pi();
  const auto b = aig.create_pi();
  const auto c = aig.create_pi();
  const auto d = aig.create_pi();
  const auto e = aig.create_pi();
  const auto f = aig.create_pi();
  const auto g = aig.create_pi();
  const auto h = aig.create_pi();

  const auto f1 = aig.create_and( !a, b );
  const auto f2 = aig.create_and( f1, !c );
  const auto f3 = aig.create_and( d, e );
  const auto f4 = aig.create_and( f, !g );
  const auto f5 = aig.create_and( f4, h );
  const auto f6 = aig.create_and( f2, f3 );
  const auto f7 = aig.create_and( f5, f6 );

  aig.create_po( f7 );

  emap_params ps;
  ps.matching_mode = emap_params::structural;
  emap_stats st;
  cell_view<block_network> ntk = emap<8>( aig, lib, ps, &st );

  const float eps{ 0.005f };

  CHECK( ntk.size() == 15u );
  CHECK( ntk.num_pis() == 8u );
  CHECK( ntk.num_pos() == 1u );
  CHECK( ntk.num_gates() == 5u );
  CHECK( st.area > 12.0f - eps );
  CHECK( st.area < 12.0f + eps );
  CHECK( st.delay > 5.8f - eps );
  CHECK( st.delay < 5.8f + eps );
}

TEST_CASE( "Emap with hybrid matching", "[emap]" )
{
  std::vector<gate> gates;

  std::istringstream in( large_library );
  auto result = lorina::read_genlib( in, genlib_reader( gates ) );
  CHECK( result == lorina::return_code::success );

  tech_library<8> lib( gates );

  aig_network aig;
  const auto a = aig.create_pi();
  const auto b = aig.create_pi();
  const auto c = aig.create_pi();
  const auto d = aig.create_pi();
  const auto e = aig.create_pi();
  const auto f = aig.create_pi();
  const auto g = aig.create_pi();
  const auto h = aig.create_pi();

  const auto f1 = aig.create_and( !a, b );
  const auto f2 = aig.create_and( f1, !c );
  const auto f3 = aig.create_and( d, e );
  const auto f4 = aig.create_and( f, !g );
  const auto f5 = aig.create_and( f4, h );
  const auto f6 = aig.create_and( f2, f3 );
  const auto f7 = aig.create_and( f5, f6 );

  aig.create_po( f7 );

  emap_params ps;
  ps.matching_mode = emap_params::hybrid;
  emap_stats st;
  cell_view<block_network> ntk = emap<8>( aig, lib, ps, &st );

  const float eps{ 0.005f };

  CHECK( ntk.size() == 15u );
  CHECK( ntk.num_pis() == 8u );
  CHECK( ntk.num_pos() == 1u );
  CHECK( ntk.num_gates() == 5u );
  CHECK( st.area > 12.0f - eps );
  CHECK( st.area < 12.0f + eps );
  CHECK( st.delay > 5.8f - eps );
  CHECK( st.delay < 5.8f + eps );
}

TEST_CASE( "Emap with arrival times", "[emap]" )
{
  std::vector<gate> gates;

  std::istringstream in( large_library );
  auto result = lorina::read_genlib( in, genlib_reader( gates ) );
  CHECK( result == lorina::return_code::success );

  tech_library<6> lib( gates );

  aig_network aig;
  const auto a = aig.create_pi();
  const auto b = aig.create_pi();
  const auto c = aig.create_pi();
  const auto d = aig.create_pi();
  const auto e = aig.create_pi();
  const auto f = aig.create_pi();
  const auto g = aig.create_pi();
  const auto h = aig.create_pi();

  const auto f1 = aig.create_and( !a, b );
  const auto f2 = aig.create_and( f1, !c );
  const auto f3 = aig.create_and( d, e );
  const auto f4 = aig.create_and( f, !g );
  const auto f5 = aig.create_and( f4, h );
  const auto f6 = aig.create_and( f2, f3 );
  const auto f7 = aig.create_and( f5, f6 );

  aig.create_po( f7 );

  emap_params ps;
  ps.matching_mode = emap_params::boolean;
  emap_stats st;

  ps.arrival_times = std::vector<double>( 8 );
  ps.arrival_times[0] = 0.0;
  ps.arrival_times[1] = 1.0;
  ps.arrival_times[2] = 2.0;
  ps.arrival_times[3] = 3.0;
  ps.arrival_times[4] = 4.0;
  ps.arrival_times[5] = 5.0;
  ps.arrival_times[6] = 6.0;
  ps.arrival_times[7] = 7.0;

  cell_view<block_network> ntk = emap<6>( aig, lib, ps, &st );

  const float eps{ 0.005f };

  CHECK( ntk.size() == 27u );
  CHECK( ntk.num_pis() == 8u );
  CHECK( ntk.num_pos() == 1u );
  CHECK( ntk.num_gates() == 17u );
  CHECK( st.area > 24.0f - eps );
  CHECK( st.area < 24.0f + eps );
  CHECK( st.delay > 12.6f - eps );
  CHECK( st.delay < 12.6f + eps );
}

TEST_CASE( "Emap with global required times", "[emap]" )
{
  std::vector<gate> gates;

  std::istringstream in( test_library );
  auto result = lorina::read_genlib( in, genlib_reader( gates ) );
  CHECK( result == lorina::return_code::success );

  tech_library<6> lib( gates );

  aig_network aig;
  
  std::vector<aig_network::signal> a( 8 ), b( 8 );
  std::generate( a.begin(), a.end(), [&aig]() { return aig.create_pi(); } );
  std::generate( b.begin(), b.end(), [&aig]() { return aig.create_pi(); } );
  auto carry = aig.get_constant( false );

  carry_ripple_adder_inplace( aig, a, b, carry );

  std::for_each( a.begin(), a.end(), [&]( auto f ) { aig.create_po( f ); } );
  aig.create_po( carry );

  emap_params ps;
  ps.matching_mode = emap_params::boolean;
  ps.required_time = 20.0; // real delay 15.7
  emap_stats st;

  cell_view<block_network> ntk = emap<6>( aig, lib, ps, &st );

  const float eps{ 0.005f };

  CHECK( ntk.size() == 34 );
  CHECK( ntk.num_pis() == 16u );
  CHECK( ntk.num_pos() == 9u );
  CHECK( ntk.num_gates() == 16u );
  CHECK( st.area > 63.0f - eps );
  CHECK( st.area < 63.0f + eps );
  CHECK( st.delay < 20.0f + eps );
}

TEST_CASE( "Emap with required times", "[emap]" )
{
  std::vector<gate> gates;

  std::istringstream in( test_library );
  auto result = lorina::read_genlib( in, genlib_reader( gates ) );
  CHECK( result == lorina::return_code::success );

  tech_library<6> lib( gates );

  aig_network aig;
  
  std::vector<aig_network::signal> a( 8 ), b( 8 );
  std::generate( a.begin(), a.end(), [&aig]() { return aig.create_pi(); } );
  std::generate( b.begin(), b.end(), [&aig]() { return aig.create_pi(); } );
  auto carry = aig.get_constant( false );

  carry_ripple_adder_inplace( aig, a, b, carry );

  emap_params ps;
  ps.matching_mode = emap_params::boolean;
  // ps.required_time = 20.0; // real delay 15.7
  emap_stats st;

  std::for_each( a.begin(), a.end(), [&]( auto f ) { aig.create_po( f ); ps.required_times.push_back( 19.0 ); } );
  aig.create_po( carry );
  ps.required_times.push_back( 20.0 );

  cell_view<block_network> ntk = emap<6>( aig, lib, ps, &st );

  const float eps{ 0.005f };

  CHECK( ntk.size() == 34 );
  CHECK( ntk.num_pis() == 16u );
  CHECK( ntk.num_pos() == 9u );
  CHECK( ntk.num_gates() == 16u );
  CHECK( st.area > 63.0f - eps );
  CHECK( st.area < 63.0f + eps );
  CHECK( st.delay < 20.0f + eps );
}

TEST_CASE( "Emap with required time relaxation", "[emap]" )
{
  std::vector<gate> gates;

  std::istringstream in( test_library );
  auto result = lorina::read_genlib( in, genlib_reader( gates ) );
  CHECK( result == lorina::return_code::success );

  tech_library<6> lib( gates );

  aig_network aig;
  
  std::vector<aig_network::signal> a( 8 ), b( 8 );
  std::generate( a.begin(), a.end(), [&aig]() { return aig.create_pi(); } );
  std::generate( b.begin(), b.end(), [&aig]() { return aig.create_pi(); } );
  auto carry = aig.get_constant( false );

  carry_ripple_adder_inplace( aig, a, b, carry );

  std::for_each( a.begin(), a.end(), [&]( auto f ) { aig.create_po( f ); } );
  aig.create_po( carry );

  emap_params ps;
  ps.matching_mode = emap_params::boolean;
  ps.relax_required = 27.5; // real delay 15.7
  emap_stats st;

  cell_view<block_network> ntk = emap<6>( aig, lib, ps, &st );

  const float eps{ 0.005f };

  CHECK( ntk.size() == 34 );
  CHECK( ntk.num_pis() == 16u );
  CHECK( ntk.num_pos() == 9u );
  CHECK( ntk.num_gates() == 16u );
  CHECK( st.area > 63.0f - eps );
  CHECK( st.area < 63.0f + eps );
  CHECK( st.delay < 20.0f + eps );
}

TEST_CASE( "Emap with supergates", "[emap]" )
{
  std::vector<gate> gates;
  super_lib super_data;

  std::istringstream in_lib( test_library );
  auto result = lorina::read_genlib( in_lib, genlib_reader( gates ) );
  CHECK( result == lorina::return_code::success );

  std::istringstream in_super( super_library );
  result = lorina::read_super( in_super, super_reader( super_data ) );
  CHECK( result == lorina::return_code::success );

  tech_library<3, classification_type::p_configurations> lib( gates, super_data );

  aig_network aig;
  const auto a = aig.create_pi();
  const auto b = aig.create_pi();
  const auto c = aig.create_pi();

  const auto n4 = aig.create_and( a, b );
  const auto n5 = aig.create_and( b, c );
  const auto f = aig.create_and( n4, n5 );
  aig.create_po( f );

  emap_params ps;
  emap_stats st;
  binding_view<klut_network> luts = emap_klut( aig, lib, ps, &st );

  const float eps{ 0.005f };

  CHECK( luts.size() == 8u );
  CHECK( luts.num_pis() == 3u );
  CHECK( luts.num_pos() == 1u );
  CHECK( luts.num_gates() == 3u );
  CHECK( st.area == 9.0f );
  CHECK( st.delay > 3.4f - eps );
  CHECK( st.delay < 3.4f + eps );
}

TEST_CASE( "Emap with supergates 2", "[emap]" )
{
  std::vector<gate> gates;
  super_lib super_data;

  std::istringstream in_lib( test_library );
  auto result = lorina::read_genlib( in_lib, genlib_reader( gates ) );
  CHECK( result == lorina::return_code::success );

  std::istringstream in_super( super_library );
  result = lorina::read_super( in_super, super_reader( super_data ) );
  CHECK( result == lorina::return_code::success );

  tech_library<3, classification_type::p_configurations> lib( gates, super_data );

  aig_network aig;
  const auto a = aig.create_pi();
  const auto b = aig.create_pi();
  const auto c = aig.create_pi();

  const auto n4 = aig.create_and( a, b );
  const auto n5 = aig.create_and( b, c );
  const auto f = aig.create_and( n4, n5 );
  aig.create_po( f );

  emap_params ps;
  emap_stats st;
  cell_view<block_network> luts = emap( aig, lib, ps, &st );

  const float eps{ 0.005f };

  CHECK( luts.size() == 8u );
  CHECK( luts.num_pis() == 3u );
  CHECK( luts.num_pos() == 1u );
  CHECK( luts.num_gates() == 3u );
  CHECK( st.area == 9.0f );
  CHECK( st.delay > 3.4f - eps );
  CHECK( st.delay < 3.4f + eps );
}

TEST_CASE( "Emap on circuit with don't touch gates", "[emap]" )
{
  std::vector<gate> gates;

  std::istringstream in( test_library );
  auto result = lorina::read_genlib( in, genlib_reader( gates ) );
  CHECK( result == lorina::return_code::success );

  tech_library<3, classification_type::np_configurations> lib( gates );

  klut_network klut;
  const auto a = klut.create_pi();
  const auto b = klut.create_pi();
  const auto c = klut.create_pi();
  const auto d = klut.create_pi();

  const auto n5 = klut.create_xor( c, d );
  const auto n6 = klut.create_not( n5 );
  const auto n7 = klut.create_xor( a, b );
  const auto sum = klut.create_xor( n6, n7 );
  const auto carry = klut.create_maj( a, b, n5 );

  klut.create_po( sum );
  klut.create_po( carry );

  binding_view<klut_network> b_klut{ klut, gates };
  dont_touch_view<binding_view<klut_network>> db_klut{ b_klut };

  REQUIRE( db_klut.add_binding_with_check( klut.get_node( n5 ), 4 ) );
  db_klut.select_dont_touch( klut.get_node( n5 ) );
  REQUIRE( db_klut.add_binding_with_check( klut.get_node( n6 ), 0 ) );
  db_klut.select_dont_touch( klut.get_node( n6 ) );

  emap_params ps;
  ps.map_multioutput = true;
  ps.area_oriented_mapping = true;
  emap_stats st;
  binding_view<klut_network> luts = emap_klut( db_klut, lib, ps, &st );

  const float eps{ 0.005f };

  CHECK( luts.size() == 10u );
  CHECK( luts.num_pis() == 4u );
  CHECK( luts.num_pos() == 2u );
  CHECK( luts.num_gates() == 4u );
  CHECK( st.area == Approx( 13.0 ) );
  CHECK( luts.compute_area() == Approx( st.area ) );
  CHECK( st.delay > 5.8f - eps );
  CHECK( st.delay < 5.8f + eps );
}

TEST_CASE( "Emap on circuit with don't touch cells", "[emap]" )
{
  std::vector<gate> gates;

  std::istringstream in( test_library );
  auto result = lorina::read_genlib( in, genlib_reader( gates ) );
  CHECK( result == lorina::return_code::success );

  tech_library<3, classification_type::np_configurations> lib( gates );

  klut_network klut;
  const auto a = klut.create_pi();
  const auto b = klut.create_pi();
  const auto c = klut.create_pi();
  const auto d = klut.create_pi();

  const auto n5 = klut.create_xor( c, d );
  const auto n6 = klut.create_not( n5 );
  const auto n7 = klut.create_xor( a, b );
  const auto sum = klut.create_xor( n6, n7 );
  const auto carry = klut.create_maj( a, b, n5 );

  klut.create_po( sum );
  klut.create_po( carry );

  binding_view<klut_network> b_klut{ klut, gates };
  dont_touch_view<binding_view<klut_network>> db_klut{ b_klut };

  REQUIRE( db_klut.add_binding_with_check( klut.get_node( n5 ), 4 ) );
  db_klut.select_dont_touch( klut.get_node( n5 ) );
  REQUIRE( db_klut.add_binding_with_check( klut.get_node( n6 ), 0 ) );
  db_klut.select_dont_touch( klut.get_node( n6 ) );

  emap_params ps;
  ps.map_multioutput = true;
  ps.area_oriented_mapping = true;
  emap_stats st;
  cell_view<block_network> luts = emap( db_klut, lib, ps, &st );

  const float eps{ 0.005f };

  CHECK( luts.size() == 10u );
  CHECK( luts.num_pis() == 4u );
  CHECK( luts.num_pos() == 2u );
  CHECK( luts.num_gates() == 4u );
  CHECK( st.area == Approx( 13.0 ) );
  CHECK( luts.compute_area() == Approx( st.area ) );
  CHECK( st.delay > 5.8f - eps );
  CHECK( st.delay < 5.8f + eps );
}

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

TEST_CASE( "Emap visits the PO driver through overlapping half-adder candidates", "[emap][emap_recovery][emap_ha_order]" )
{
  aig_network aig;
  auto const a = aig.create_pi(), b = aig.create_pi();
  emap_params ps;
  ps.map_multioutput = true;
  ps.use_match_alternatives = false;
  ps.area_flow_rounds = ps.ela_rounds = ps.eswp_rounds = 0;
  emap_stats st;

  SECTION( "dense-3947 with a PO driven by a carry consumer" )
  {
    auto lib = recovery_tech_library(
        "GATE inv 0.35 O=!a; PIN * UNKNOWN 1 999 1.35 0 1.35 0\n"
        "GATE nor 4.35 O=!(a+b); PIN * UNKNOWN 1 999 0.6 0 0.6 0\n"
        "GATE ha 3.35 C=!(a*b); PIN * UNKNOWN 1 999 0.75 0 0.75 0\n"
        "GATE ha 3.35 S=!(a^b); PIN * UNKNOWN 1 999 1.05 0 1.05 0\n" );
    auto const c = aig.create_pi();
    auto const carry = aig.create_and( c, b );
    auto const neither = aig.create_and( !c, !b );
    auto const sum = aig.create_nor( carry, neither );
    auto const driver = aig.create_and( !a, carry );
    // Both dangling fanouts participate in tuple discovery.
    aig.create_and( !carry, !sum );
    aig.create_and( sum, !carry );
    aig.create_po( driver );

    auto const mapped = emap( aig, lib, ps, &st );
    check_recovery_mapping( aig, mapped, ps, st );
    CHECK( mapped.has_cell( mapped.get_node( mapped.po_at( 0 ) ) ) );
  }

  SECTION( "dense-5476 with only the sum pin live" )
  {
    auto lib = recovery_tech_library(
        "GATE inv 0.1 O=!a; PIN * UNKNOWN 1 999 0.15 0 0.15 0\n"
        "GATE ha 1.6 C=!(a*b); PIN * UNKNOWN 1 999 1.35 0 1.35 0\n"
        "GATE ha 1.6 S=a^b; PIN * UNKNOWN 1 999 1.35 0 1.35 0\n" );
    auto const carry = aig.create_and( a, b );
    auto const lower = aig.create_and( b, carry );
    auto const neither = aig.create_and( !a, !b );
    aig.create_nor( lower, neither );
    aig.create_and( a, carry );
    auto const a_only = aig.create_and( a, !b );
    auto const b_only = aig.create_and( !a, b );
    aig.create_po( !aig.create_nor( a_only, b_only ) );

    ps.area_oriented_mapping = true;
    auto const mapped = emap( aig, lib, ps, &st );
    check_recovery_mapping( aig, mapped, ps, st );
    auto const po = mapped.po_at( 0 );
    auto const ha = mapped.get_node( po );
    REQUIRE( mapped.has_cell( ha ) );
    auto const& cell = mapped.get_cell( ha );
    REQUIRE( cell.name == "ha" );
    REQUIRE( cell.gates.size() == 2u );
    CHECK( cell.gates[0].output_name == "C" );
    CHECK( kitty::to_hex( cell.gates[0].function ) == "7" );
    CHECK( cell.gates[1].output_name == "S" );
    CHECK( kitty::to_hex( cell.gates[1].function ) == "6" );
    CHECK( mapped.get_output_pin( po ) == 1u );
    CHECK( mapped.fanout_size_pin( ha, 0 ) == 0u );
    CHECK( mapped.fanout_size_pin( ha, 1 ) == 1u );
    CHECK( mapped.num_gates() == 1u );
    CHECK( st.area == Approx( 1.6 ) );
  }
}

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

        std::ostringstream os;
        write_verilog_with_cell( mapped, os );
        CHECK( os.str().find( "fa " ) != std::string::npos );
        CHECK( os.str().find( ".C (" ) != std::string::npos );
        CHECK( os.str().find( ".S (" ) != std::string::npos );
        if ( phases & 1 )
          CHECK( os.str().find( carry_only ? ".C (y0)" : ".S (y0)" ) != std::string::npos );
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

TEST_CASE( "Emap preserves an output shared by conflicting half-adder candidates", "[emap][emap_recovery]" )
{
  auto lib = recovery_tech_library( test_library );
  aig_network aig;
  auto a = aig.create_pi(), b = aig.create_pi();
  auto carry = aig.create_and( a, b );
  auto sum = aig.create_nor( carry, aig.create_nor( a, b ) );
  aig.create_and( !carry, sum );
  aig.create_po( sum );

  emap_params ps;
  ps.map_multioutput = true;
  ps.area_flow_rounds = ps.ela_rounds = 0;
  emap_stats st;
  auto mapped = emap( aig, lib, ps, &st );
  check_recovery_mapping( aig, mapped, ps, st );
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

TEST_CASE( "Emap measures an area-flow round after replacing an earlier fanin", "[emap][emap_recovery][intermediate_arrivals]" )
{
  auto lib = recovery_tech_library(
      "GATE inv 0.1 O=!a; PIN * UNKNOWN 1 999 0.75 0 0.75 0\n"
      "GATE nor 3.6 O=!(a+b); PIN * UNKNOWN 1 999 0.6 0 0.6 0\n"
      "GATE xnor2 2.85 O=!(a^b); PIN * UNKNOWN 1 999 1.2 0 1.2 0\n"
      "GATE ha 5.1 C=!(a*b); PIN * UNKNOWN 1 999 2.1 0 2.1 0\n"
      "GATE ha 5.1 S=!(a^b); PIN * UNKNOWN 1 999 2.1 0 2.1 0\n" );

  aig_network aig;
  std::array<aig_network::signal, 6> pi;
  for ( auto& input : pi )
    input = aig.create_pi();
  auto carry = aig.create_and( pi[1], !pi[5] );
  auto other = aig.create_and( !pi[1], pi[5] );
  auto sum = aig.create_and( !carry, !other );
  aig.create_and( !pi[1], sum ); // Preserve the fanouts used in tuple discovery.
  auto both = aig.create_and( pi[0], carry );
  auto neither = aig.create_and( !pi[0], !carry );
  auto consumer = aig.create_and( !both, !neither );
  aig.create_and( pi[0], both );
  aig.create_po( consumer );
  aig.create_po( !sum );

  emap_params ps;
  ps.map_multioutput = ps.area_oriented_mapping = ps.verbose = true;
  ps.use_match_alternatives = false;
  ps.area_flow_rounds = 1;
  ps.ela_rounds = ps.eswp_rounds = 0;
  emap_stats st;
  auto mapped = emap( aig, lib, ps, &st );
  auto times = check_recovery_mapping( aig, mapped, ps, st );
  REQUIRE( count_cells( mapped, "ha" ) == 1 );
  CHECK( times[0] == Approx( 4.80 ) );
  CHECK( times[1] == Approx( 2.85 ) );
  CHECK( st.area == Approx( 8.25 ) );

  // This round installs the final cover. Its worst delay must include the consumer of carry.
  REQUIRE_FALSE( st.round_stats.empty() );
  double round_delay{};
  REQUIRE( std::sscanf( st.round_stats.back().c_str(), "[i] AreaFlow : Delay = %lf", &round_delay ) == 1 );
  CHECK( round_delay == Approx( times[0] ) );
}

TEST_CASE( "Emap seeds the first recovery round from the physical area-oriented match", "[emap][emap_recovery][attained_deadline][initial_attained_deadline]" )
{
  auto lib = recovery_tech_library(
      "GATE inv 0.1 O=!a; PIN * UNKNOWN 1 999 0.45 0 0.45 0\n"
      "GATE and2 2.85 O=a*b; PIN * UNKNOWN 1 999 2.7 0 2.7 0\n"
      "GATE xnor2 1.1 O=!(a^b); PIN * UNKNOWN 1 999 1.35 0 1.35 0\n"
      "GATE ha 0.35 C=!(a*b); PIN * UNKNOWN 1 999 0.45 0 0.45 0\n"
      "GATE ha 0.35 S=!(a^b); PIN * UNKNOWN 1 999 2.85 0 2.85 0\n" );

  emap_params ps;
  ps.map_multioutput = true;
  ps.area_oriented_mapping = true;
  ps.use_match_alternatives = false;
  ps.arrival_times = { 1.0, 1.2, 1.2 };
  ps.required_times = { 9.76 };
  ps.ela_rounds = ps.eswp_rounds = 0u;
  for ( auto rounds : { 0u, 1u } )
  {
    CAPTURE( rounds );
    aig_network aig;
    auto a = aig.create_pi();
    auto b = aig.create_pi();
    auto c = aig.create_pi();
    aig.create_and( b, c );
    auto ac = aig.create_and( a, c );
    auto shared = aig.create_and( c, ac );
    auto neither_ac = aig.create_and( !a, !c );
    auto first_sum = aig.create_and( !shared, !neither_ac );
    auto side = aig.create_and( ac, first_sum );
    auto neither = aig.create_and( !b, !shared );
    auto both = aig.create_and( b, shared );
    auto second_sum = aig.create_and( !neither, !both );
    aig.create_and( !neither, !second_sum );
    auto branch = aig.create_and( a, second_sum );
    aig.create_and( !a, !second_sum );
    auto root = aig.create_and( !both, !branch );
    auto side_user = aig.create_and( first_sum, !side );
    aig.create_and( !side_user, first_sum );
    aig.create_po( !root );
    ps.area_flow_rounds = rounds;
    emap_stats st;
    auto mapped = emap( aig, lib, ps, &st );
    check_recovery_mapping( aig, mapped, ps, st );
  }
}

TEST_CASE( "Paired timing preserves a separately bound external cell", "[emap][emap_recovery][fixed_external]" )
{
  std::vector<gate> gates;
  std::istringstream input(
      "GATE inv 1.6 O=!a; PIN * UNKNOWN 1 999 0.9 0 0.9 0\n"
      "GATE nor 0.1 O=!(a+b); PIN * UNKNOWN 1 999 0.6 0 0.6 0\n"
      "GATE fixed 20 O=a*b; PIN a UNKNOWN 1 999 3.2 0 2.0 0 PIN b UNKNOWN 1 999 3.6 0 1.0 0\n"
      "GATE ha 4.1 C=a*b; PIN a UNKNOWN 1 999 1.95 0 1.4 0 PIN b UNKNOWN 1 999 2.05 0 1.5 0\n"
      "GATE ha 4.1 S=a^b; PIN a UNKNOWN 1 999 0.15 0 0.08 0 PIN b UNKNOWN 1 999 0.25 0 0.09 0\n" );
  REQUIRE( lorina::read_genlib( input, genlib_reader( gates ) ) == lorina::return_code::success );
  tech_library<3> lib( gates );
  for ( double target : { 6.0, 9.0 } )
  {
    aig_network aig;
    auto a = aig.create_pi(), b = aig.create_pi(), c = aig.create_pi();
    auto carry = aig.create_and( a, !b );
    auto other = aig.create_and( !a, b );
    auto sum = aig.create_and( !carry, !other );
    auto sink = aig.create_and( c, carry );
    aig.create_po( sum );
    aig.create_po( sink );
    binding_view<aig_network> bound{ aig, gates };
    dont_touch_view<binding_view<aig_network>> fixed{ bound };
    fixed.add_binding( aig.get_node( sink ), 2 );
    fixed.select_dont_touch( aig.get_node( sink ) );
    emap_params ps;
    ps.map_multioutput = true;
    ps.area_flow_rounds = ps.ela_rounds = 0;
    ps.eswp_rounds = 1;
    ps.arrival_times = { 0.4, 0.4, 0.0 };
    ps.required_times = { 1.8, target };
    emap_stats stats;
    auto mapped = emap( fixed, lib, ps, &stats );
    auto oracle = ps;
    oracle.required_times.clear();
    auto times = check_recovery_mapping( aig, mapped, oracle, stats );
    REQUIRE( count_cells( mapped, "fixed" ) == 1u );
    REQUIRE( times[1] <= target );
    if ( target == 6.0 )
    {
      CHECK( count_cells( mapped, "ha" ) == 0u );
      CHECK( times[0] == Approx( 2.5 ) );
      CHECK( times[1] == Approx( 5.5 ) );
    }
  }
}

TEST_CASE( "Emap preserves the selected output of a bound multi-output cell", "[emap][emap_recovery][fixed_external]" )
{
  std::vector<gate> gates;
  std::istringstream input(
      "GATE inv 1 O=!a; PIN * UNKNOWN 1 999 0.4 0 0.4 0\n"
      "GATE ha 4 C=a*b; PIN * UNKNOWN 1 999 2.1 0 2.1 0\n"
      "GATE ha 4 S=a^b; PIN * UNKNOWN 1 999 0.6 0 0.6 0\n" );
  REQUIRE( lorina::read_genlib( input, genlib_reader( gates ) ) == lorina::return_code::success );
  tech_library<3> lib( gates );
  klut_network source;
  auto a = source.create_pi(), b = source.create_pi();
  auto sum = source.create_xor( a, b );
  source.create_po( sum );
  binding_view<klut_network> bound{ source, gates };
  dont_touch_view<binding_view<klut_network>> fixed{ bound };
  fixed.add_binding( source.get_node( sum ), 2 );
  fixed.select_dont_touch( source.get_node( sum ) );
  emap_params ps;
  ps.map_multioutput = true;
  ps.required_times = { 0.7 };
  emap_stats st;
  auto mapped = emap( fixed, lib, ps, &st );
  auto times = check_recovery_mapping( source, mapped, ps, st );
  CHECK( times[0] == Approx( 0.6 ) );
  CHECK( count_cells( mapped, "ha" ) == 1u );
}

TEST_CASE( "Emap keeps fixed gates at the boundary of adder cuts", "[emap][emap_recovery][fixed_external]" )
{
  auto lib = recovery_tech_library(
      "GATE inv 1 O=!a; PIN * UNKNOWN 1 999 1 0 1 0\n"
      "GATE and2 1 O=a*b; PIN * UNKNOWN 1 999 1 0 1 0\n"
      "GATE fixed 30 O=a*b; PIN * UNKNOWN 1 999 3 0 3 0\n"
      "GATE ha 1 C=a*b; PIN * UNKNOWN 1 999 0.25 0 0.25 0\n"
      "GATE ha 1 S=a^b; PIN * UNKNOWN 1 999 0.5 0 0.5 0\n" );
  aig_network aig;
  auto a = aig.create_pi(), b = aig.create_pi();
  auto carry = aig.create_and( a, b );
  auto neither = aig.create_and( !a, !b );
  auto sum = aig.create_and( !carry, !neither );
  aig.create_po( carry );
  aig.create_po( sum );

  for ( auto gate : { carry, sum, neither } )
  {
    binding_view<aig_network> bound{ aig, lib.get_gates() };
    dont_touch_view fixed{ bound };
    REQUIRE( fixed.add_binding_with_check( aig.get_node( gate ), 2 ) );
    fixed.select_dont_touch( aig.get_node( gate ) );
    for ( bool area : { false, true } )
    {
      CAPTURE( aig.get_node( gate ), area );
      emap_params ps;
      ps.map_multioutput = true;
      ps.area_oriented_mapping = area;
      ps.required_time = 10;
      emap_stats st;
      auto mapped = emap( fixed, lib, ps, &st );
      check_recovery_mapping( aig, mapped, ps, st );
      CHECK( count_cells( mapped, "fixed" ) == 1u );
      CHECK( count_cells( mapped, "ha" ) == 0u );
    }
  }
}

TEST_CASE( "Emap propagates a fixed consumer deadline during initialization", "[emap][emap_recovery][fixed_external]" )
{
  tech_library_params tps;
  tps.load_minimum_size_only = false;
  auto lib = recovery_tech_library(
      "GATE inv 1 O=!a; PIN * UNKNOWN 1 999 1 0 1 0\n"
      "GATE fast 5 O=a*b; PIN * UNKNOWN 1 999 1 0 1 0\n"
      "GATE slow 1 O=a*b; PIN * UNKNOWN 1 999 5 0 5 0\n"
      "GATE fixed 30 O=a*b; PIN * UNKNOWN 1 999 3 0 3 0\n", tps );
  aig_network aig;
  auto a = aig.create_pi(), b = aig.create_pi();
  auto ab = aig.create_and( a, b );
  auto c = aig.create_pi();
  auto sink = aig.create_and( ab, !c );
  aig.create_po( !sink );
  topo_view ordered{ aig };
  REQUIRE( ordered.node_to_index( aig.get_node( ab ) ) != aig.node_to_index( aig.get_node( ab ) ) );
  binding_view<decltype( ordered )> bound{ ordered, lib.get_gates() };
  dont_touch_view fixed{ bound };
  REQUIRE( fixed.add_binding_with_check( aig.get_node( sink ), 3 ) );
  fixed.select_dont_touch( aig.get_node( sink ) );
  emap_params ps;
  ps.area_flow_rounds = ps.ela_rounds = 0;
  ps.required_times = { 5 };
  emap_stats st;
  auto mapped = emap( fixed, lib, ps, &st );
  auto times = check_recovery_mapping( aig, mapped, ps, st );
  CHECK( times[0] == Approx( 5.0 ) );
  CHECK( count_cells( mapped, "fast" ) == 1u );
  auto luts = emap_klut( fixed, lib, ps );
  default_simulator<kitty::dynamic_truth_table> sim( aig.num_pis() );
  CHECK( simulate<kitty::dynamic_truth_table>( luts, sim ) == simulate<kitty::dynamic_truth_table>( aig, sim ) );
}

TEST_CASE( "Emap handles a fixed gate without a physical binding", "[emap][emap_recovery][fixed_external]" )
{
  auto lib = recovery_tech_library( test_library );
  aig_network aig;
  auto a = aig.create_pi(), b = aig.create_pi();
  auto gate = aig.create_and( a, b );
  aig.create_po( !gate );
  binding_view<aig_network> bound{ aig, lib.get_gates() };
  dont_touch_view fixed{ bound };
  fixed.select_dont_touch( aig.get_node( gate ) );
  emap_params ps;
  ps.map_multioutput = true;
  ps.required_times = { 1 };
  emap_stats st;
  auto mapped = emap( fixed, lib, ps, &st );
  REQUIRE_FALSE( st.mapping_error );
  REQUIRE( mapped.num_gates() == 2u );
  auto inverter = mapped.get_node( mapped.po_at( 0 ) );
  REQUIRE( mapped.has_cell( inverter ) );
  CHECK( mapped.get_cell( inverter ).name == "inv1" );
  mapped.foreach_fanin( inverter, [&]( auto f ) {
    CHECK_FALSE( mapped.has_cell( mapped.get_node( f ) ) );
    CHECK( mapped.node_function( mapped.get_node( f ) ) == aig.node_function( aig.get_node( gate ) ) );
  } );
  CHECK( st.area == Approx( 1.0 ) );
  CHECK( st.delay == Approx( 0.9 ) );
}

TEST_CASE( "Emap accepts a phase exactly at its timing tolerance", "[emap][emap_recovery]" )
{
  auto lib = recovery_tech_library( recovery_library );
  aig_network aig;
  auto a = aig.create_pi(), b = aig.create_pi();
  aig.create_po( aig.create_and( a, b ) );
  emap_params ps;
  ps.required_times = { 1.0 - 0.0005f };
  emap_stats st;
  auto mapped = emap( aig, lib, ps, &st );
  check_recovery_mapping( aig, mapped, ps, st );
}

TEST_CASE( "Emap detaches physical inputs when cleanup retires a fixed box", "[emap][emap_recovery][fixed_external]" )
{
  auto lib = recovery_tech_library(
      "GATE inv 5.1 O=!a; PIN * UNKNOWN 1 999 0.75 0 0.75 0\n"
      "GATE and2 4.35 O=a*b; PIN * UNKNOWN 1 999 2.85 0 2.85 0\n"
      "GATE ha 1.6 C=!(a*b); PIN * UNKNOWN 1 999 2.4 0 2.4 0\n"
      "GATE ha 1.6 S=a^b; PIN * UNKNOWN 1 999 1.35 0 1.35 0\n" );
  aig_network aig;
  auto a = aig.create_pi(), b = aig.create_pi();
  auto left = aig.create_and( a, !b );
  auto box = aig.create_and( !left, !b );
  auto right = aig.create_and( b, !box );
  auto carry = aig.create_and( left, !right );
  aig.create_nor( carry, aig.create_and( !left, right ) );
  aig.create_po( !carry );
  binding_view<aig_network> bound{ aig, lib.get_gates() };
  dont_touch_view fixed{ bound };
  REQUIRE( fixed.add_binding_with_check( aig.get_node( box ), 1 ) );
  fixed.select_dont_touch( aig.get_node( box ) );
  emap_params ps;
  ps.map_multioutput = ps.area_oriented_mapping = true;
  ps.area_flow_rounds = ps.ela_rounds = 0;
  emap_stats st;
  auto mapped = emap( fixed, lib, ps, &st );
  check_recovery_mapping( aig, mapped, ps, st );
  CHECK( st.area == Approx( 14.55 ) );
}

TEST_CASE( "Emap reports the refined cover when no adder tuple is available", "[emap][emap_recovery]" )
{
  tech_library_params tps;
  tps.load_minimum_size_only = false;
  auto lib = recovery_tech_library(
      "GATE inv 1 O=!a; PIN * UNKNOWN 1 999 1 0 1 0\n"
      "GATE fast 5 O=a*b; PIN * UNKNOWN 1 999 1 0 1 0\n"
      "GATE slow 1 O=a*b; PIN * UNKNOWN 1 999 5 0 5 0\n", tps );
  aig_network aig;
  auto a = aig.create_pi(), b = aig.create_pi();
  aig.create_po( aig.create_and( a, b ) );
  emap_params ps;
  ps.area_flow_rounds = ps.ela_rounds = 0;
  ps.required_times = { 5 };
  emap_stats st;
  auto mapped = emap( aig, lib, ps, &st );
  auto times = check_recovery_mapping( aig, mapped, ps, st );
  CHECK( times[0] == Approx( 5.0 ) );
  CHECK( count_cells( mapped, "slow" ) == 1u );
}
