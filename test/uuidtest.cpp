//          Copyright David Lawrence Bien 1997 - 2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          https://www.boost.org/LICENSE_1_0.txt).

// uuidtest.cpp
// Unit tests of _compat.inl's UUIDCreate(), UUIDToString() and UUIDFromString(). Built twice on Linux ( test/
//  CMakeLists.txt ): uuidtest of libuuid, uuidtest_nolibuuid with BIENUTIL_NO_LIBUUID ( bienutil's own version 4
//  UUIDs ) - the same assertions of each, so that the two are seen to agree. Elsewhere once, of the system's UUIDs.
// dbien
// 29NOV2026

#include "bienutiltest.h"
#include <set>
#include <string>

std::string g_strProgramName;

namespace ns_bienutiltest
{
__BIENUTIL_USING_NAMESPACE

static std::string StrOf( const vtyUUID & _ruuid )
{
  vtyUUIDString uus;
  EXPECT_EQ( UUIDToString( _ruuid, uus, sizeof uus ), 0 );
  return std::string( uus );
}
static bool FIsLowerHexForm( const std::string & _rstr )
{
  if ( 36 != _rstr.size() )
    return false;
  for ( size_t n = 0; n < _rstr.size(); ++n )
  {
    const char c = _rstr[ n ];
    if ( ( 8 == n ) || ( 13 == n ) || ( 18 == n ) || ( 23 == n ) )
    {
      if ( '-' != c )
        return false;
    }
    else if ( !( ( ( c >= '0' ) && ( c <= '9' ) ) || ( ( c >= 'a' ) && ( c <= 'f' ) ) ) )
      return false;
  }
  return true;
}

// A UUID written out: 8-4-4-4-12 digits of lower case; read again, the same UUID; and of a random one the version 4
//  and the variant 10 ( RFC 9562, 4.1 and 4.2 ) - libuuid's uuid_generate() makes such a one where it has a random
//  source, as every Linux has. 10,000 made: none twice.
TEST( UUID, MadeWrittenAndRead )
{
  std::set< std::string > setSeen;
  for ( int i = 0; i < 10000; ++i )
  {
    vtyUUID uuid;
    UUIDCreate( uuid );
    const std::string str = StrOf( uuid );
    ASSERT_TRUE( FIsLowerHexForm( str ) ) << str;
#ifndef WIN32
    EXPECT_EQ( str[ 14 ], '4' ) << str;
    EXPECT_NE( std::string( "89ab" ).find( str[ 19 ] ), std::string::npos ) << str;
#endif
    EXPECT_TRUE( setSeen.insert( str ).second ) << str;
    vtyUUID uuidRead;
    ASSERT_EQ( UUIDFromString( str.c_str(), uuidRead ), 0 ) << str;
    EXPECT_EQ( memcmp( &uuid, &uuidRead, sizeof uuid ), 0 ) << str;
  }
}

// A UUID of known bytes ( RFC 9562's example of version 4, Appendix A.3 ): read in either case, written in lower.
TEST( UUID, KnownBytes )
{
  vtyUUID uuid;
  ASSERT_EQ( UUIDFromString( "919108F7-52D1-4320-9BAC-F847DB4148A8", uuid ), 0 );
  EXPECT_EQ( StrOf( uuid ), "919108f7-52d1-4320-9bac-f847db4148a8" );
#ifndef WIN32 // Of Windows' UUID the first three fields are integers of the machine's order; elsewhere bytes as written.
  const unsigned char rgby[ 16 ] = { 0x91, 0x91, 0x08, 0xf7, 0x52, 0xd1, 0x43, 0x20, 0x9b, 0xac, 0xf8, 0x47, 0xdb, 0x41, 0x48, 0xa8 };
  EXPECT_EQ( memcmp( &uuid, rgby, 16 ), 0 );
#endif
  vtyUUID uuidLower;
  ASSERT_EQ( UUIDFromString( "919108f7-52d1-4320-9bac-f847db4148a8", uuidLower ), 0 );
  EXPECT_EQ( memcmp( &uuid, &uuidLower, sizeof uuid ), 0 );
}

// What is not a UUID is refused, and the UUID given is left as it was.
TEST( UUID, NotAUuid )
{
  for ( const char * psz : { "919108f7x52d1-4320-9bac-f847db4148a8", "919108f7-52d1-4320-9bac-f847db4148ag", "g19108f7-52d1-4320-9bac-f847db4148a8",
                             "919108f7-52d14-320-9bac-f847db4148a8", "919108f7-52d1-4320-9bac-f847db4148a-" } ) // 36 characters each: a shorter one is
                                                                                       //  UUIDFromString()'s Assert.
  {
    vtyUUID uuid;
    memset( &uuid, 0x5a, sizeof uuid );
    EXPECT_NE( UUIDFromString( psz, uuid ), 0 ) << psz;
#if defined( __linux__ ) && defined( BIENUTIL_NO_LIBUUID )
    unsigned char rgby[ sizeof uuid ];
    memset( rgby, 0x5a, sizeof rgby );
    EXPECT_EQ( memcmp( &uuid, rgby, sizeof uuid ), 0 ) << psz;
#endif
  }
}

} // namespace ns_bienutiltest
