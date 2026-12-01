/*
SimpleRasters library - Simplified working with raster using GDAL.
MIT Licence
Copyright (C) 2023 Jan Caha
*/
#pragma once

#include <array>
#include <filesystem>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <variant>
#include <vector>

#include "cpl_error.h"
#include "gdal.h"
#include "gdal_priv.h"
#include "ogr_geometry.h"

#if defined( SIMPLERASTERS_STATIC )
#define SIMPLERASTERS_API
#elif defined( _WIN32 ) || defined( __CYGWIN__ )
#ifdef SIMPLERASTERS_EXPORTS
#define SIMPLERASTERS_API __declspec( dllexport )
#else
#define SIMPLERASTERS_API __declspec( dllimport )
#endif
#elif defined( __GNUC__ ) || defined( __clang__ )
#define SIMPLERASTERS_API __attribute__( ( visibility( "default" ) ) )
#else
#define SIMPLERASTERS_API
#endif

//////////
// Structs
//////////

struct RasterCoord
{
    double row = 0.0;
    double col = 0.0;
};

struct WorldCoord
{
    double x = 0.0;
    double y = 0.0;
};

//////////
// Classes
//////////

class SIMPLERASTERS_API AbstractRaster
{
  public:
    bool isValid() const;

    int xSize() const;
    int ySize() const;

    int height() const { return ySize(); };

    int width() const { return xSize(); };

    std::size_t cellsInBand() const;

    double xCellSize() const;
    double yCellSize() const;
    bool hasSquareCells() const;

    RasterCoord transformCoordinatesToRaster( double x, double y ) const;
    WorldCoord transformCoordinatesToWorld( double row, double col ) const;

    RasterCoord transformCoordinatesToRaster( const OGRPoint &p ) const;
    WorldCoord transformCoordinatesToWorld( const OGRPoint &p ) const;

    RasterCoord transformCoordinatesToRaster( const std::shared_ptr<OGRPoint> &p ) const;
    WorldCoord transformCoordinatesToWorld( const std::shared_ptr<OGRPoint> &p ) const;

    bool isInside( double x, double y ) const;
    bool isInside( const std::shared_ptr<OGRPoint> &p ) const;
    bool isInside( const OGRPoint &p ) const;

    bool isProjected() const;

    std::string error() const;

    OGRSpatialReference crs() const { return mCrs; }

    const std::array<double, 6> &geoTransform() const { return mGeoTransform; }

    OGRPolygon boundingBox() const;

    OGRPolygon extent() const { return boundingBox(); };

    bool sameDimensions( const AbstractRaster &other ) const;
    bool sameCrs( const AbstractRaster &other ) const;
    bool sameGeotransform( const AbstractRaster &other,
                           double epsilon = 4 * std::numeric_limits<double>::epsilon() ) const;

  protected:
    bool mValid = false;
    std::string mError;

    int mRows = 0;
    int mCols = 0;

    OGRSpatialReference mCrs;

    // Cell values are always stored as doubles, GDAL converts from/to the
    // raster data type (mDataType) on read and write.
    std::unique_ptr<double[]> mData;
    bool mDataValid = false;

    std::array<double, 6> mGeoTransform = { 0.0, 1.0, 0.0, 0.0, 0.0, 1.0 };

    void storeLastErrorMessage();

    void setUpGDAL();

    void transformCoordinatesToRaster( const double &x, const double &y, double &row, double &col ) const;
    void transformCoordinatesToWorld( const double &row, const double &col, double &x, double &y ) const;

    void transformCoordinatesToRaster( const std::shared_ptr<OGRPoint> &p, double &row, double &col ) const;
    void transformCoordinatesToWorld( const std::shared_ptr<OGRPoint> &p, double &x, double &y ) const;

    void bBoxCoordinates( double &minX, double &maxX, double &minY, double &maxY ) const;
};

class SIMPLERASTERS_API SingleBandRaster : public AbstractRaster
{
  public:
    SingleBandRaster() {};
    SingleBandRaster( const std::filesystem::path &path, const GDALDataType dataType = GDALDataType::GDT_Unknown,
                      const size_t bandNumber = 1 );
    SingleBandRaster( int rows, int cols, const std::array<double, 6> &geoTransform, const OGRSpatialReference &crs,
                      GDALDataType dataType, std::optional<double> noData = std::nullopt );
    SingleBandRaster( const SingleBandRaster &other, const bool copyValues );
    SingleBandRaster( const SingleBandRaster &other, const GDALDataType dataType, const bool copyValues = false );

    SingleBandRaster( const SingleBandRaster & ) = delete;
    SingleBandRaster &operator=( const SingleBandRaster & ) = delete;

    SingleBandRaster( SingleBandRaster &&other ) noexcept;
    SingleBandRaster &operator=( SingleBandRaster &&other ) noexcept;

    bool isDataValid() const;

    std::size_t cells() const;

    double value( const double row, const double column ) const;
    double value( const int row, const int column ) const;
    double value( const std::size_t index ) const;

    std::optional<double> tryValue( double row, double column ) const;
    std::optional<double> tryValue( int row, int column ) const;
    std::optional<double> tryValue( std::size_t index ) const;

    std::optional<double> tryValueAt( double x, double y ) const;
    double valueAt( const double x, const double y ) const;
    bool isNoDataAt( const double x, const double y ) const;

    bool isNoData( const double row, const double column ) const;
    bool isNoData( const int row, const int column ) const;
    bool isNoData( const std::size_t index ) const;

    double noData() const;
    void setNoData( double value );
    void clearNoData();
    bool hasNoData() const;

    double cornerValue( const double row, const double column ) const;

    void writeValue( const int row, const int column, const double value );
    void writeValue( const std::size_t index, const double value );
    void writeValueAt( const double x, const double y, const double value );

    void prefillValues( const double value );

    bool saveFile( const std::filesystem::path &filename, const std::string &driverName = "GTiff",
                   const std::vector<std::string> &creationOptions = {} );

    std::size_t dataSize() const;
    std::span<const double> data() const;

    GDALDataType gdalDataType() const;

    bool sameDataType( const SingleBandRaster &other ) const;
    bool sameValues( const SingleBandRaster &other,
                     const double epsilon = 4 * std::numeric_limits<double>::epsilon() ) const;

  protected:
    GDALDataType mDataType = GDALDataType::GDT_Unknown;

    double mNoData = std::numeric_limits<double>::quiet_NaN();
    bool mHasNoData = false;

    void prepareDataArray();
    std::size_t toIndex( int row, int column ) const;
};

class SIMPLERASTERS_API ProjectedSquareCellRaster : public SingleBandRaster
{
  public:
    ProjectedSquareCellRaster( const std::filesystem::path &path, GDALDataType dataType = GDALDataType::GDT_Unknown,
                               const size_t bandNumber = 1 );
    ProjectedSquareCellRaster( int rows, int cols, const std::array<double, 6> &geoTransform,
                               const OGRSpatialReference &crs, GDALDataType dataType,
                               std::optional<double> noData = std::nullopt );
    ProjectedSquareCellRaster( const SingleBandRaster &other, const bool copyValues = false );
    ProjectedSquareCellRaster( const SingleBandRaster &other, const GDALDataType dataType,
                               const bool copyValues = false );

    double cellSize() const { return xCellSize(); }

  private:
    void validate();
};

//////////
// Functions
//////////

namespace simplerasters
{
    SIMPLERASTERS_API std::string rasterFormatsFileFilters();

    SIMPLERASTERS_API bool compareValues( const double &a, const double &b,
                                          double epsilon = 4 * std::numeric_limits<double>::epsilon() );
} // namespace simplerasters