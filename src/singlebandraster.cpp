#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

#include "api/simplerasters.h"
#include "helpers.h"

SingleBandRaster::SingleBandRaster( SingleBandRaster &&other ) noexcept
    : AbstractRaster( std::move( other ) ), mDataType( other.mDataType ), mNoData( other.mNoData ),
      mHasNoData( other.mHasNoData )
{
    other.mValid = false;
    other.mDataValid = false;
    other.mRows = 0;
    other.mCols = 0;
    other.mDataType = GDALDataType::GDT_Unknown;
    other.mNoData = std::numeric_limits<double>::quiet_NaN();
    other.mHasNoData = false;
}

SingleBandRaster &SingleBandRaster::operator=( SingleBandRaster &&other ) noexcept
{
    if ( this != &other )
    {
        AbstractRaster::operator=( std::move( other ) );
        mDataType = other.mDataType;
        mNoData = other.mNoData;
        mHasNoData = other.mHasNoData;

        other.mValid = false;
        other.mDataValid = false;
        other.mRows = 0;
        other.mCols = 0;
        other.mDataType = GDALDataType::GDT_Unknown;
        other.mNoData = std::numeric_limits<double>::quiet_NaN();
        other.mHasNoData = false;
    }

    return *this;
}

SingleBandRaster::SingleBandRaster( const std::filesystem::path &path, const GDALDataType dataType,
                                    const size_t bandNumber )
{

    setUpGDAL();

    CPLErrorHandlerPusher errorHandler( CPLQuietErrorHandler );
    CPLErrorReset();

    const std::string utf8Path = pathToUtf8( path );
    GDALDatasetUniquePtr dataset =
        GDALDatasetUniquePtr( GDALDataset::FromHandle( GDALOpen( utf8Path.c_str(), GA_ReadOnly ) ) );

    mValid = false;
    mDataValid = false;

    if ( !dataset )
    {

        storeLastErrorMessage();
        return;
    }

    const OGRSpatialReference *spatialRef = dataset->GetSpatialRef();
    if ( spatialRef )
    {
        mCrs = OGRSpatialReference( *spatialRef );
    }

    mGeoTransform = { { 0.0, 1.0, 0.0, 0.0, 0.0, 1.0 } };
    CPLErr res = GDALGetGeoTransform( dataset.get(), mGeoTransform.data() );

    if ( res != CPLErr::CE_None )
    {
        storeLastErrorMessage();
        if ( mError.empty() )
        {
            mError = "Failed to read geotransform.";
        }
        return;
    }

    if ( bandNumber > static_cast<std::size_t>( std::numeric_limits<int>::max() ) )
    {
        mError = "Illegal band number.";
        return;
    }

    GDALRasterBand *band = dataset->GetRasterBand( static_cast<int>( bandNumber ) );

    if ( !band )
    {
        storeLastErrorMessage();
        return;
    }

    const int rows = dataset->GetRasterYSize();
    const int cols = dataset->GetRasterXSize();
    if ( rows <= 0 || cols <= 0 )
    {
        mError = "Raster has invalid dimensions.";
        return;
    }

    mRows = rows;
    mCols = cols;

    if ( dataType == GDALDataType::GDT_Unknown )
    {
        mDataType = band->GetRasterDataType();
    }
    else
    {
        mDataType = dataType;
    }

    int noDataSet = 0;
    const double sourceNoData = band->GetNoDataValue( &noDataSet );
    mHasNoData = noDataSet != 0;
    mNoData =
        mHasNoData ? convertValueForDataType( sourceNoData, mDataType ) : std::numeric_limits<double>::quiet_NaN();

    prepareDataArray();

    CPLErr ret = band->RasterIO( GDALRWFlag::GF_Read, 0, 0, mCols, mRows, mData.get(), mCols, mRows,
                                 GDALDataType::GDT_Float64, 0, 0 );

    if ( ret != CPLErr::CE_None )
    {
        mData.reset();
        mRows = 0;
        mCols = 0;
        storeLastErrorMessage();
        return;
    }

    if ( !GDALDataTypeIsFloating( mDataType ) ||
         ( mHasNoData && !simplerasters::compareValues( sourceNoData, mNoData ) ) )
    {
        for ( std::size_t i = 0; i < cells(); i++ )
        {
            if ( mHasNoData && simplerasters::compareValues( mData[i], sourceNoData ) )
            {
                mData[i] = mNoData;
            }
            else
            {
                mData[i] = convertValueForDataType( mData[i], mDataType );
            }
        }
    }

    mValid = true;
    mDataValid = true;
}

SingleBandRaster::SingleBandRaster( const int rows, const int cols, const std::array<double, 6> &geoTransform,
                                    const OGRSpatialReference &crs, const GDALDataType dataType,
                                    const std::optional<double> noData )
{
    mValid = false;
    mDataValid = false;

    if ( rows <= 0 || cols <= 0 )
    {
        mError = "Raster has invalid dimensions.";
        return;
    }

    if ( dataType == GDALDataType::GDT_Unknown )
    {
        mError = "Invalid raster data type.";
        return;
    }

    mRows = rows;
    mCols = cols;
    mGeoTransform = geoTransform;
    mCrs = crs;
    mDataType = dataType;

    if ( noData.has_value() )
    {
        mHasNoData = true;
        mNoData = convertValueForDataType( *noData, mDataType );
    }
    else
    {
        mHasNoData = false;
        mNoData = std::numeric_limits<double>::quiet_NaN();
    }

    prepareDataArray();

    if ( mHasNoData || GDALDataTypeIsFloating( mDataType ) )
    {
        prefillValues( mNoData );
    }
    else
    {
        prefillValues( 0.0 );
    }

    mValid = true;
    mDataValid = true;
}

bool SingleBandRaster::isDataValid() const { return mDataValid; }

void SingleBandRaster::prepareDataArray() { mData = std::make_unique<double[]>( cells() ); }

std::size_t SingleBandRaster::toIndex( int row, int column ) const
{
    return static_cast<std::size_t>( row ) * mCols + column;
}

double SingleBandRaster::noData() const { return mNoData; }

void SingleBandRaster::setNoData( double value )
{
    mNoData = value;
    mHasNoData = true;
}

void SingleBandRaster::clearNoData()
{
    mHasNoData = false;
    mNoData = std::numeric_limits<double>::quiet_NaN();
}

bool SingleBandRaster::hasNoData() const { return mHasNoData; }

bool SingleBandRaster::isNoData( int row, int column ) const
{
    return simplerasters::compareValues( value( row, column ), noData() );
}

bool SingleBandRaster::isNoData( std::size_t index ) const
{
    return simplerasters::compareValues( value( index ), noData() );
}

double SingleBandRaster::value( int row, int column ) const
{
    if ( row < 0 || row >= mRows || column < 0 || column >= mCols )
    {
        return mNoData;
    }

    return value( toIndex( row, column ) );
}

double SingleBandRaster::value( std::size_t index ) const
{
    if ( !mData )
    {
        return mNoData;
    }

    if ( index >= cells() )
    {
        return mNoData;
    }

    return mData[index];
}

std::size_t SingleBandRaster::cells() const { return cellsInBand(); };

void SingleBandRaster::prefillValues( const double value )
{
    if ( mData )
    {
        const double converted = convertValueForDataType( value, mDataType );
        std::fill_n( mData.get(), cells(), converted );
    }
}

void SingleBandRaster::writeValue( const int row, const int column, const double value )
{
    if ( row >= mRows || column >= mCols || row < 0 || column < 0 )
    {
        return;
    }

    std::size_t index = toIndex( row, column );
    writeValue( index, value );
}

void SingleBandRaster::writeValue( const std::size_t index, const double value )
{
    if ( !mData )
    {
        return;
    }

    if ( index >= cells() )
    {
        return;
    }

    mData[index] = convertValueForDataType( value, mDataType );
}

void SingleBandRaster::writeValueAt( const double x, const double y, const double value )
{
    double row, col;
    transformCoordinatesToRaster( x, y, row, col );
    if ( std::isnan( row ) || std::isnan( col ) )
    {
        return;
    }

    writeValue( static_cast<int>( std::floor( row ) ), static_cast<int>( std::floor( col ) ), value );
}

bool SingleBandRaster::isNoData( double row, double column ) const
{
    if ( std::isnan( row ) || std::isnan( column ) )
    {
        return true;
    }

    // floor instead of cast, so that coordinates just outside the raster
    // (e.g. row -0.5) do not truncate towards zero into the edge cells
    return isNoData( static_cast<int>( std::floor( row ) ), static_cast<int>( std::floor( column ) ) );
}

double SingleBandRaster::value( double row, double column ) const
{
    if ( std::isnan( row ) || std::isnan( column ) )
    {
        return mNoData;
    }

    return value( static_cast<int>( std::floor( row ) ), static_cast<int>( std::floor( column ) ) );
}

double SingleBandRaster::cornerValue( const double row, const double column ) const
{

    if ( isNoData( row, column ) )
    {
        return mNoData;
    }

    double defaultValue = value( row, column );

    double xL = column - 0.5;
    double yL = row - 0.5;
    double xU = column + 0.5;
    double yU = row + 0.5;

    if ( isNoData( yL, xL ) || isNoData( yL, xU ) || isNoData( yU, xL ) || isNoData( yU, xU ) )
    {
        return defaultValue;
    }

    double value1, value2, value3, value4;
    value1 = value( yL, xL );
    value2 = value( yL, xU );
    value3 = value( yU, xL );
    value4 = value( yU, xU );

    return ( value1 + value2 + value3 + value4 ) / 4;
}

double SingleBandRaster::valueAt( const double x, const double y ) const
{
    double row, col;
    transformCoordinatesToRaster( x, y, row, col );
    return value( row, col );
}

std::optional<double> SingleBandRaster::tryValue( const std::size_t index ) const
{
    if ( !mData || !mDataValid || index >= cells() )
    {
        return std::nullopt;
    }

    const double val = mData[index];
    if ( std::isnan( val ) || ( mHasNoData && simplerasters::compareValues( val, mNoData ) ) )
    {
        return std::nullopt;
    }

    return val;
}

std::optional<double> SingleBandRaster::tryValue( const int row, const int column ) const
{
    if ( row < 0 || row >= mRows || column < 0 || column >= mCols )
    {
        return std::nullopt;
    }

    return tryValue( toIndex( row, column ) );
}

std::optional<double> SingleBandRaster::tryValue( const double row, const double column ) const
{
    if ( std::isnan( row ) || std::isnan( column ) )
    {
        return std::nullopt;
    }

    return tryValue( static_cast<int>( std::floor( row ) ), static_cast<int>( std::floor( column ) ) );
}

std::optional<double> SingleBandRaster::tryValueAt( const double x, const double y ) const
{
    const auto [row, col] = transformCoordinatesToRaster( x, y );
    return tryValue( row, col );
}

bool SingleBandRaster::isNoDataAt( const double x, const double y ) const
{
    double row, col;
    transformCoordinatesToRaster( x, y, row, col );
    return isNoData( row, col );
}

bool SingleBandRaster::saveFile( const std::filesystem::path &filename, const std::string &driverName,
                                 const std::vector<std::string> &creationOptions )
{
    if ( !mValid || !mData || !mDataValid || mRows <= 0 || mCols <= 0 )
    {
        mError = "Cannot save invalid raster.";
        return false;
    }

    setUpGDAL();

    CPLErrorHandlerPusher errorHandler( CPLQuietErrorHandler );
    CPLErrorReset();

    const std::string utf8Filename = pathToUtf8( filename );

    GDALDriver *driver = GDALDriver::FromHandle( GDALGetDriverByName( driverName.c_str() ) );

    if ( !driver )
    {
        mError = "GDAL driver not found: " + driverName;
        return false;
    }

    CPLStringList gdalOptions;
    for ( const auto &option : creationOptions )
    {
        gdalOptions.AddString( option.c_str() );
    }

    auto populateDataset = [&]( GDALDataset *dataset ) -> bool
    {
        if ( !mCrs.IsEmpty() )
        {
            dataset->SetSpatialRef( &mCrs );
        }
        dataset->SetGeoTransform( mGeoTransform.data() );

        GDALRasterBand *band = dataset->GetRasterBand( 1 );
        if ( !band )
        {
            storeLastErrorMessage();
            return false;
        }

        if ( mHasNoData )
        {
            band->SetNoDataValue( mNoData );
        }

        // buffer type is GDT_Float64 because mData stores doubles, GDAL converts
        // to the band data type (mDataType) while writing
        CPLErr ret = band->RasterIO( GDALRWFlag::GF_Write, 0, 0, mCols, mRows, mData.get(), mCols, mRows,
                                     GDALDataType::GDT_Float64, 0, 0 );

        if ( ret != CPLErr::CE_None )
        {
            storeLastErrorMessage();
            return false;
        }

        return true;
    };

    auto closeDataset = [&]( GDALDatasetUniquePtr &dataset ) -> bool
    {
        CPLErr closeRet = GDALClose( dataset.release() );
        if ( closeRet != CPLErr::CE_None )
        {
            storeLastErrorMessage();
            if ( mError.empty() )
            {
                mError = "Failed to close output dataset.";
            }
            return false;
        }
        return true;
    };

    if ( CSLFetchBoolean( driver->GetMetadata(), GDAL_DCAP_CREATE, FALSE ) )
    {
        GDALDatasetUniquePtr dataset(
            driver->Create( utf8Filename.c_str(), mCols, mRows, 1, mDataType, gdalOptions.List() ) );

        if ( !dataset )
        {
            storeLastErrorMessage();
            return false;
        }

        if ( !populateDataset( dataset.get() ) )
        {
            return false;
        }

        return closeDataset( dataset );
    }

    if ( CSLFetchBoolean( driver->GetMetadata(), GDAL_DCAP_CREATECOPY, FALSE ) )
    {
        GDALDriver *memDriver = GDALDriver::FromHandle( GDALGetDriverByName( "MEM" ) );
        if ( !memDriver )
        {
            mError = "GDAL MEM driver not available.";
            return false;
        }

        GDALDatasetUniquePtr memDataset( memDriver->Create( "", mCols, mRows, 1, mDataType, nullptr ) );
        if ( !memDataset )
        {
            storeLastErrorMessage();
            return false;
        }

        if ( !populateDataset( memDataset.get() ) )
        {
            return false;
        }

        GDALDatasetUniquePtr outDataset(
            driver->CreateCopy( utf8Filename.c_str(), memDataset.get(), FALSE, gdalOptions.List(), nullptr, nullptr ) );

        if ( !outDataset )
        {
            storeLastErrorMessage();
            return false;
        }

        return closeDataset( outDataset );
    }

    mError = "GDAL driver does not support creating files: " + driverName;
    return false;
}

SingleBandRaster::SingleBandRaster( const SingleBandRaster &other, const GDALDataType dataType, const bool copyValues )
{
    mRows = other.mRows;
    mCols = other.mCols;
    mCrs = other.mCrs;
    mGeoTransform = other.mGeoTransform;
    mHasNoData = other.mHasNoData;
    mError = other.mError;
    mValid = other.mValid;

    mDataType = dataType;
    mNoData =
        mHasNoData ? convertValueForDataType( other.mNoData, mDataType ) : std::numeric_limits<double>::quiet_NaN();

    if ( !mValid || cells() == 0 )
    {
        mDataValid = false;
        return;
    }

    prepareDataArray();

    if ( copyValues )
    {
        if ( !other.mDataValid || !other.mData )
        {
            mData.reset();
            mDataValid = false;
            return;
        }

        if ( mDataType == other.mDataType )
        {
            std::copy_n( other.mData.get(), cells(), mData.get() );
        }
        else
        {
            for ( std::size_t i = 0; i < cells(); i++ )
            {
                if ( mHasNoData && simplerasters::compareValues( other.mData[i], other.mNoData ) )
                {
                    mData[i] = mNoData;
                }
                else
                {
                    mData[i] = convertValueForDataType( other.mData[i], mDataType );
                }
            }
        }

        mDataValid = true;
    }
    else
    {
        if ( mHasNoData || GDALDataTypeIsFloating( mDataType ) )
        {
            prefillValues( mNoData );
        }
        else
        {
            prefillValues( 0.0 );
        }
        mDataValid = true;
    }
}

SingleBandRaster::SingleBandRaster( const SingleBandRaster &other, const bool copyValues )
    : SingleBandRaster( other, other.mDataType, copyValues )
{
}

std::size_t SingleBandRaster::dataSize() const { return GDALGetDataTypeSizeBytes( mDataType ) * cells(); }

std::span<const double> SingleBandRaster::data() const
{
    if ( !mData || !mDataValid )
    {
        return {};
    }

    return { mData.get(), cells() };
}

GDALDataType SingleBandRaster::gdalDataType() const { return mDataType; }

bool SingleBandRaster::sameDataType( const SingleBandRaster &other ) const { return mDataType == other.gdalDataType(); }

bool SingleBandRaster::sameValues( const SingleBandRaster &other, const double epsilon ) const
{
    if ( !mDataValid || !other.mDataValid || !sameDimensions( other ) )
    {
        return false;
    }

    for ( size_t i = 0; i < cells(); i++ )
    {
        if ( !simplerasters::compareValues( mData[i], other.mData[i], epsilon ) )
        {
            return false;
        }
    }

    return true;
}