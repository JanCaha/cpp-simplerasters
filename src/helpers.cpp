#include <algorithm>
#include <cctype>
#include <cmath>
#include <mutex>
#include <sstream>

#include "api/simplerasters.h"
#include "helpers.h"

void registerGDAL()
{
    static std::once_flag gdalInitFlag;

    std::call_once( gdalInitFlag, []() { GDALAllRegister(); } );
}

std::string metadataValue( GDALMajorObject *object, const std::string &key )
{
    if ( !object )
    {
        return {};
    }

    const char *value = object->GetMetadataItem( key.c_str() );
    return value ? std::string( value ) : std::string();
}

bool metadataEquals( GDALMajorObject *object, const std::string &key, const std::string &expectedValue )
{
    const std::string realValue = metadataValue( object, key );

    return std::ranges::equal( realValue, expectedValue, []( unsigned char a, unsigned char b )
                               { return std::tolower( a ) == std::tolower( b ); } );
}

std::vector<std::string> splitBy( const std::string &input, const char split )
{
    std::vector<std::string> strings;

    std::istringstream f( input );
    std::string s;

    while ( std::getline( f, s, split ) )
    {
        if ( !s.empty() )
        {
            strings.push_back( s );
        }
    }

    return strings;
}

std::string fileFilter( GDALMajorObject *object )
{
    const std::string extensions = metadataValue( object, GDAL_DMD_EXTENSIONS );
    const std::vector<std::string> exts = splitBy( extensions, ' ' );

    if ( exts.empty() )
    {
        return "";
    }

    std::string name = metadataValue( object, GDAL_DMD_LONGNAME );
    const std::size_t openParen = name.find( '(' );
    if ( openParen != std::string::npos )
    {
        const std::size_t closeParen = name.rfind( ')' );
        if ( closeParen != std::string::npos && closeParen > openParen )
        {
            name.erase( openParen, closeParen - openParen + 1 );
        }
    }

    while ( !name.empty() && std::isspace( static_cast<unsigned char>( name.back() ) ) )
    {
        name.pop_back();
    }

    std::string res = name + " (";
    for ( std::size_t i = 0; i < exts.size(); i++ )
    {
        if ( i != 0 )
        {
            res += " ";
        }
        res += "*." + exts[i];
    }
    res += ")";

    return res;
}

double convertValueForDataType( const double value, const GDALDataType dataType )
{
    if ( dataType == GDALDataType::GDT_Unknown )
    {
        return value;
    }

    if ( std::isnan( value ) && !GDALDataTypeIsFloating( dataType ) )
    {
        return 0.0;
    }

    return GDALAdjustValueToDataType( dataType, value, nullptr, nullptr );
}

std::string pathToUtf8( const std::filesystem::path &path )
{
    const auto u8 = path.u8string();
    return std::string( reinterpret_cast<const char *>( u8.data() ), u8.size() );
}

std::string simplerasters::rasterFormatsFileFilters()
{
    registerGDAL();

    std::string completeFileFilter;
    GDALDriverManager *dm = GetGDALDriverManager();

    int count = dm->GetDriverCount();
    GDALDriver *driver;
    for ( int i = 0; i < count; i++ )
    {
        driver = dm->GetDriver( i );

        if ( metadataEquals( driver, "DCAP_RASTER", "YES" ) )
        {
            std::string driverFileFilter = fileFilter( driver );
            if ( !driverFileFilter.empty() )
            {
                if ( completeFileFilter.empty() )
                {
                    completeFileFilter += driverFileFilter;
                }
                else
                {
                    completeFileFilter += ";;" + driverFileFilter;
                }
            }
        }
    }

    return completeFileFilter;
}

bool simplerasters::compareValues( const double &a, const double &b, double epsilon )
{
    if ( std::isnan( a ) && std::isnan( b ) )
    {
        return true;
    }

    if ( a == b )
    {
        return true;
    }

    // scale the tolerance to the magnitude of the compared values, otherwise
    // the default epsilon is meaningless for values far from 1 (e.g. nodata
    // -3.4e+38 or projected coordinates)
    const double scale = std::max( { 1.0, std::abs( a ), std::abs( b ) } );

    return std::abs( a - b ) <= epsilon * scale;
}