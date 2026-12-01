#include "api/simplerasters.h"

ProjectedSquareCellRaster::ProjectedSquareCellRaster( const std::filesystem::path &path, GDALDataType dataType,
                                                      const size_t bandNumber )
    : SingleBandRaster( path, dataType, bandNumber )
{
    if ( !isValid() )
    {
        return;
    }
    validate();
}

ProjectedSquareCellRaster::ProjectedSquareCellRaster( const int rows, const int cols,
                                                      const std::array<double, 6> &geoTransform,
                                                      const OGRSpatialReference &crs, const GDALDataType dataType,
                                                      const std::optional<double> noData )
    : SingleBandRaster( rows, cols, geoTransform, crs, dataType, noData )
{
    if ( !isValid() )
    {
        return;
    }
    validate();
}

void ProjectedSquareCellRaster::validate()
{
    const bool hadValidData = mDataValid;
    mValid = false;
    mDataValid = false;

    if ( !hasSquareCells() )
    {
        mError = "Non square cells not allowed.";
        return;
    }

    if ( !isProjected() )
    {
        mError = "Raster is not projected.";
        return;
    }

    mDataValid = hadValidData;
    mValid = true;
}

ProjectedSquareCellRaster::ProjectedSquareCellRaster( const SingleBandRaster &other, const bool copyValues )
    : SingleBandRaster( other, copyValues )
{
    if ( !isValid() )
    {
        return;
    }
    validate();
}

ProjectedSquareCellRaster::ProjectedSquareCellRaster( const SingleBandRaster &other, const GDALDataType dataType,
                                                      const bool copyValues )
    : SingleBandRaster( other, dataType, copyValues )
{
    if ( !isValid() )
    {
        return;
    }
    validate();
}