#include <algorithm>
#include <cmath>

#include "api/simplerasters.h"
#include "helpers.h"

int AbstractRaster::xSize() const { return mCols; }

int AbstractRaster::ySize() const { return mRows; }

std::size_t AbstractRaster::cellsInBand() const
{
    if ( mRows <= 0 || mCols <= 0 )
    {
        return 0;
    }

    return static_cast<std::size_t>( mRows ) * static_cast<std::size_t>( mCols );
}

double AbstractRaster::xCellSize() const { return std::abs( mGeoTransform[1] ); }

double AbstractRaster::yCellSize() const { return std::abs( mGeoTransform[5] ); }

bool AbstractRaster::hasSquareCells() const { return simplerasters::compareValues( xCellSize(), yCellSize() ); }

void AbstractRaster::storeLastErrorMessage()
{
    mError = CPLGetLastErrorMsg();
    CPLErrorReset();
}

std::string AbstractRaster::error() const { return mError; }

RasterCoord AbstractRaster::transformCoordinatesToRaster( const double x, const double y ) const
{
    std::array<double, 6> invGeoTransform{};

    if ( !GDALInvGeoTransform( mGeoTransform.data(), invGeoTransform.data() ) )
    {
        const double nan = std::numeric_limits<double>::quiet_NaN();
        return { nan, nan };
    }

    const double col = invGeoTransform[0] + invGeoTransform[1] * x + invGeoTransform[2] * y;
    const double row = invGeoTransform[3] + invGeoTransform[4] * x + invGeoTransform[5] * y;
    return { row, col };
}

RasterCoord AbstractRaster::transformCoordinatesToRaster( const OGRPoint &p ) const
{
    return transformCoordinatesToRaster( p.getX(), p.getY() );
}

RasterCoord AbstractRaster::transformCoordinatesToRaster( const std::shared_ptr<OGRPoint> &p ) const
{
    if ( !p )
    {
        const double nan = std::numeric_limits<double>::quiet_NaN();
        return { nan, nan };
    }

    return transformCoordinatesToRaster( p->getX(), p->getY() );
}

void AbstractRaster::transformCoordinatesToRaster( const double &x, const double &y, double &row, double &col ) const
{
    const auto [r, c] = transformCoordinatesToRaster( x, y );
    row = r;
    col = c;
}

void AbstractRaster::transformCoordinatesToRaster( const std::shared_ptr<OGRPoint> &p, double &row, double &col ) const
{
    const auto [r, c] = transformCoordinatesToRaster( p );
    row = r;
    col = c;
}

WorldCoord AbstractRaster::transformCoordinatesToWorld( const double row, const double col ) const
{
    const double x = mGeoTransform[0] + mGeoTransform[1] * col + mGeoTransform[2] * row;
    const double y = mGeoTransform[3] + mGeoTransform[4] * col + mGeoTransform[5] * row;
    return { x, y };
}

WorldCoord AbstractRaster::transformCoordinatesToWorld( const OGRPoint &p ) const
{
    return transformCoordinatesToWorld( p.getY(), p.getX() );
}

WorldCoord AbstractRaster::transformCoordinatesToWorld( const std::shared_ptr<OGRPoint> &p ) const
{
    if ( !p )
    {
        const double nan = std::numeric_limits<double>::quiet_NaN();
        return { nan, nan };
    }

    return transformCoordinatesToWorld( p->getY(), p->getX() );
}

void AbstractRaster::transformCoordinatesToWorld( const double &row, const double &col, double &x, double &y ) const
{
    const auto [wx, wy] = transformCoordinatesToWorld( row, col );
    x = wx;
    y = wy;
}

void AbstractRaster::transformCoordinatesToWorld( const std::shared_ptr<OGRPoint> &p, double &x, double &y ) const
{
    const auto [wx, wy] = transformCoordinatesToWorld( p );
    x = wx;
    y = wy;
}

bool AbstractRaster::isValid() const { return mValid; }

bool AbstractRaster::isProjected() const { return mCrs.IsProjected(); };

void AbstractRaster::setUpGDAL() { registerGDAL(); }

bool AbstractRaster::isInside( const std::shared_ptr<OGRPoint> &p ) const
{
    if ( !p )
    {
        return false;
    }

    return isInside( *p );
}

void AbstractRaster::bBoxCoordinates( double &minX, double &maxX, double &minY, double &maxY ) const
{
    if ( mRows <= 0 || mCols <= 0 )
    {
        const double nan = std::numeric_limits<double>::quiet_NaN();
        minX = maxX = minY = maxY = nan;
        return;
    }

    double x0, y0, x1, y1, x2, y2, x3, y3;
    transformCoordinatesToWorld( 0.0, 0.0, x0, y0 );
    transformCoordinatesToWorld( 0.0, static_cast<double>( mCols ), x1, y1 );
    transformCoordinatesToWorld( static_cast<double>( mRows ), static_cast<double>( mCols ), x2, y2 );
    transformCoordinatesToWorld( static_cast<double>( mRows ), 0.0, x3, y3 );

    const auto [minXVal, maxXVal] = std::minmax( { x0, x1, x2, x3 } );
    const auto [minYVal, maxYVal] = std::minmax( { y0, y1, y2, y3 } );

    minX = minXVal;
    maxX = maxXVal;
    minY = minYVal;
    maxY = maxYVal;
}

bool AbstractRaster::isInside( const double x, const double y ) const
{
    if ( mRows <= 0 || mCols <= 0 )
    {
        return false;
    }

    double row = 0.0;
    double col = 0.0;
    transformCoordinatesToRaster( x, y, row, col );

    if ( std::isnan( row ) || std::isnan( col ) )
    {
        return false;
    }

    return row >= 0.0 && row < static_cast<double>( mRows ) && col >= 0.0 && col < static_cast<double>( mCols );
}

bool AbstractRaster::isInside( const OGRPoint &p ) const { return isInside( p.getX(), p.getY() ); }

OGRPolygon AbstractRaster::boundingBox() const
{
    OGRPolygon poly;

    if ( mRows <= 0 || mCols <= 0 )
    {
        return poly;
    }

    double minX, maxX, minY, maxY;

    bBoxCoordinates( minX, maxX, minY, maxY );

    OGRLinearRing ring;
    ring.addPoint( minX, minY );
    ring.addPoint( maxX, minY );
    ring.addPoint( maxX, maxY );
    ring.addPoint( minX, maxY );
    ring.addPoint( minX, minY );

    poly.addRing( &ring );

    return poly;
}

bool AbstractRaster::sameDimensions( const AbstractRaster &other ) const
{
    return mRows == other.mRows && mCols == other.mCols;
}

bool AbstractRaster::sameCrs( const AbstractRaster &other ) const { return mCrs.IsSame( &other.mCrs ); }

bool AbstractRaster::sameGeotransform( const AbstractRaster &other, const double epsilon ) const
{

    bool same;

    for ( size_t i = 0; i < 6; i++ )
    {
        same = simplerasters::compareValues( mGeoTransform.at( i ), other.mGeoTransform.at( i ), epsilon );

        if ( !same )
        {
            return false;
        }
    }

    return true;
}