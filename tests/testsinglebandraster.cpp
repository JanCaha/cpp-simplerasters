#include <cmath>
#include <filesystem>
#include <utility>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "simplerasters.h"

#include "testsettings.h"

using ::testing::HasSubstr;

class SingleBandRasterTest : public ::testing::Test
{
  protected:
    SingleBandRaster r = SingleBandRaster( TEST_DATA_DSM );
};

TEST( SingleBandRaster, NotExistingFile )
{
    SingleBandRaster r = SingleBandRaster( (std::string)TEST_DATA_DIR + "/dsm_error.tif" );
    ASSERT_FALSE( r.isValid() );
    ASSERT_FALSE( r.isDataValid() );
    ASSERT_THAT( r.error(), HasSubstr( "No such file or directory" ) );
}

TEST( SingleBandRaster, NonExistingBand )
{
    SingleBandRaster r = SingleBandRaster( TEST_DATA_DSM, GDALDataType::GDT_Float32, 2 );
    ASSERT_FALSE( r.isValid() );
    ASSERT_FALSE( r.isDataValid() );
    ASSERT_THAT( r.error(), HasSubstr( "Illegal band" ) );
}

TEST( SingleBandRaster, NonRasterFile )
{
    SingleBandRaster r = SingleBandRaster( TEST_DATA_TXT );
    ASSERT_FALSE( r.isValid() );
    ASSERT_THAT( r.error(), HasSubstr( "supported file format" ) );
}

TEST( SingleBandRaster, Types )
{
    if ( !getEnvVar( "GITHUB_ACTIONS" ).compare( "" ) )
        GTEST_SKIP() << "Skipping this test on GitHub Actions.";

    if ( atoi( GDALVersionInfo( "VERSION_NUM" ) ) > GDAL_COMPUTE_VERSION( 3, 7, 0 ) )
    {
        std::string file = (std::string)TEST_DATA_DIR + "/dsm.tif";
        std::string resultFile = (std::string)TEST_DATA_RESULTS_DIR + "/dsm_int_32.tif";
        GDALDataType dataType = GDALDataType::GDT_Int32;

        SingleBandRaster rOrig = SingleBandRaster( file );
        ASSERT_EQ( rOrig.gdalDataType(), GDALDataType::GDT_Float32 );

        SingleBandRaster r = SingleBandRaster( file, dataType );
        ASSERT_TRUE( r.isValid() );
        ASSERT_TRUE( r.isDataValid() );
        ASSERT_EQ( r.gdalDataType(), dataType );
        r.saveFile( resultFile );

        GDALDatasetUniquePtr dataset =
            GDALDatasetUniquePtr( GDALDataset::FromHandle( GDALOpen( resultFile.c_str(), GA_ReadOnly ) ) );
        std::unique_ptr<GDALRasterBand> band = std::unique_ptr<GDALRasterBand>( dataset->GetRasterBand( 1 ) );

        ASSERT_EQ( band->GetRasterDataType(), dataType );

        band.release();
        dataset.release();
    }
}

TEST_F( SingleBandRasterTest, Validity )
{
    EXPECT_TRUE( r.isValid() );
    EXPECT_TRUE( r.isDataValid() );
    EXPECT_TRUE( r.isProjected() );
}

TEST_F( SingleBandRasterTest, Sizes )
{
    EXPECT_EQ( r.xSize(), 223 );
    EXPECT_EQ( r.ySize(), 175 );
    EXPECT_EQ( r.cells(), 39025 );

    SingleBandRaster r1 = SingleBandRaster( TEST_DATA_DSM_NON_RECTANGULAR );

    EXPECT_EQ( r1.xSize(), 112 );
    EXPECT_EQ( r1.ySize(), 35 );
    EXPECT_EQ( r1.cells(), 3920 );
}

TEST_F( SingleBandRasterTest, CellSizes )
{
    EXPECT_EQ( r.xCellSize(), 1 );
    EXPECT_EQ( r.yCellSize(), 1 );
    EXPECT_TRUE( r.hasSquareCells() );

    SingleBandRaster r1 = SingleBandRaster( TEST_DATA_DSM_NON_RECTANGULAR );

    EXPECT_EQ( r1.xCellSize(), 2 );
    EXPECT_EQ( r1.yCellSize(), 5 );
    EXPECT_FALSE( r1.hasSquareCells() );
}

TEST_F( SingleBandRasterTest, IsProjected )
{
    EXPECT_TRUE( r.isProjected() );

    SingleBandRaster r1 = SingleBandRaster( TEST_DATA_DSM_4326 );

    EXPECT_FALSE( r1.isProjected() );
}

TEST_F( SingleBandRasterTest, CoordinatesTransformToRaster )
{
    double x = -336531.4064;
    double y = -1189032.2883;

    auto [row, col] = r.transformCoordinatesToRaster( x, y );
    EXPECT_EQ( (int)row, 0 );
    EXPECT_EQ( (int)col, 0 );

    x = -336308.7447;
    y = -1189206.9638;

    auto [rowEnd, colEnd] = r.transformCoordinatesToRaster( x, y );
    EXPECT_EQ( (int)rowEnd, 174 );
    EXPECT_EQ( (int)colEnd, 222 );

    std::shared_ptr<OGRPoint> p = std::make_shared<OGRPoint>( x, y );
    auto [row1, col1] = r.transformCoordinatesToRaster( p );
    EXPECT_EQ( row1, rowEnd );
    EXPECT_EQ( col1, colEnd );

    auto [row2, col2] = r.transformCoordinatesToRaster( OGRPoint( x, y ) );
    EXPECT_EQ( row2, rowEnd );
    EXPECT_EQ( col2, colEnd );
}

TEST_F( SingleBandRasterTest, CoordinatesTransformToWorld )
{
    auto [x0, y0] = r.transformCoordinatesToWorld( 0.0, 0.0 );
    EXPECT_DOUBLE_EQ( x0, -336531.64529999997 );
    EXPECT_DOUBLE_EQ( y0, -1189032.1188999999 );

    auto [x1, y1] = r.transformCoordinatesToWorld( 174.0, 222.0 );
    EXPECT_DOUBLE_EQ( x1, -336309.64529999997 );
    EXPECT_DOUBLE_EQ( y1, -1189206.1188999999 );

    auto [px, py] = r.transformCoordinatesToWorld( OGRPoint( 222.0, 174.0 ) );
    EXPECT_DOUBLE_EQ( px, x1 );
    EXPECT_DOUBLE_EQ( py, y1 );
}

TEST_F( SingleBandRasterTest, NoData )
{
    EXPECT_DOUBLE_EQ( r.noData(), -3.4028230607370965e+38 );
    EXPECT_TRUE( r.isNoData( 174, 222 ) );
    EXPECT_FALSE( r.isNoData( 0, 0 ) );
}

TEST_F( SingleBandRasterTest, Value )
{
    EXPECT_DOUBLE_EQ( r.valueAt( -336531.4064, -1189032.2883 ), 1010.5443115234375 );
    EXPECT_DOUBLE_EQ( r.valueAt( -336405.15, -1189162.79 ), 1017.5416259765625 );
    EXPECT_DOUBLE_EQ( r.valueAt( -336341.28, -1189193.62 ), 987.62017822265625 );
}

TEST_F( SingleBandRasterTest, PrefillValues )
{
    r.prefillValues( -1 );
    for ( const double v : r.data() )
    {
        EXPECT_DOUBLE_EQ( v, -1.0 );
    }
}

TEST_F( SingleBandRasterTest, SaveFile ) { r.saveFile( "/tmp/a.tif" ); }

TEST_F( SingleBandRasterTest, CopyRasterWithoutData )
{
    SingleBandRaster rCopy = SingleBandRaster( r, false );
    EXPECT_EQ( r.width(), rCopy.width() );
    EXPECT_EQ( r.height(), rCopy.height() );
    EXPECT_EQ( r.cells(), rCopy.cells() );
    EXPECT_EQ( r.isValid(), rCopy.isValid() );
    EXPECT_EQ( r.noData(), rCopy.noData() );
    EXPECT_TRUE( rCopy.isDataValid() );

    for ( size_t i = 0; i < rCopy.cells(); i++ )
    {
        EXPECT_TRUE( rCopy.isNoData( static_cast<std::size_t>( i ) ) );
    }
}

TEST_F( SingleBandRasterTest, CopyRasterWithData )
{
    SingleBandRaster rCopy = SingleBandRaster( r, true );
    EXPECT_EQ( r.width(), rCopy.width() );
    EXPECT_EQ( r.height(), rCopy.height() );
    EXPECT_EQ( r.cells(), rCopy.cells() );
    EXPECT_EQ( r.isValid(), rCopy.isValid() );
    EXPECT_EQ( r.noData(), rCopy.noData() );
    EXPECT_EQ( r.isDataValid(), rCopy.isDataValid() );

    for ( size_t i = 0; i < rCopy.cells(); i++ )
    {
        EXPECT_EQ( r.value( i ), rCopy.value( i ) );
        EXPECT_EQ( r.isNoData( i ), rCopy.isNoData( i ) );
    }
}

TEST_F( SingleBandRasterTest, CopyRasterRetype )
{
    SingleBandRaster rCopy = SingleBandRaster( r, GDALDataType::GDT_Int16, true );
    ASSERT_NE( r.dataSize(), rCopy.dataSize() );
    ASSERT_GE( r.dataSize(), rCopy.dataSize() );
    ASSERT_EQ( rCopy.valueAt( -336531.4064, -1189032.2883 ), 1011 );
    EXPECT_DOUBLE_EQ( rCopy.noData(), -32768.0 );
    EXPECT_TRUE( rCopy.isNoData( 174, 222 ) );
}

TEST_F( SingleBandRasterTest, DataSize )
{
    EXPECT_EQ( r.dataSize(), r.cells() * 4 );

    SingleBandRaster rint = SingleBandRaster( TEST_DATA_DSM_INT32 );
    EXPECT_EQ( rint.dataSize(), r.cells() * 4 );

    SingleBandRaster rfloat64 = SingleBandRaster( TEST_DATA_DSM_FLOAT64 );
    EXPECT_EQ( rfloat64.dataSize(), r.cells() * 8 );
}

TEST_F( SingleBandRasterTest, IsPointInside )
{
    OGRPoint p = OGRPoint( -336463.75, -1189114.64 );
    EXPECT_TRUE( r.isInside( p ) );

    p = OGRPoint( -336580.82, -1189006.49 );
    EXPECT_FALSE( r.isInside( p ) );

    p = OGRPoint( -336295.87, -1189221.40 );
    EXPECT_FALSE( r.isInside( p ) );
}

TEST( SingleBandRaster, EmptyRaster )
{
    SingleBandRaster r = SingleBandRaster();
    EXPECT_FALSE( r.isValid() );
    EXPECT_FALSE( r.isDataValid() );
    EXPECT_EQ( r.xSize(), 0 );
    EXPECT_EQ( r.ySize(), 0 );
    EXPECT_EQ( r.cells(), 0U );
    EXPECT_EQ( r.dataSize(), 0U );
    EXPECT_DOUBLE_EQ( r.xCellSize(), 1.0 );
    EXPECT_DOUBLE_EQ( r.yCellSize(), 1.0 );
    EXPECT_EQ( r.gdalDataType(), GDALDataType::GDT_Unknown );
    EXPECT_TRUE( std::isnan( r.value( 0, 0 ) ) );
    EXPECT_FALSE( r.isInside( OGRPoint( 0.0, 0.0 ) ) );
    EXPECT_TRUE( r.boundingBox().IsEmpty() );

    SingleBandRaster rCopy = SingleBandRaster( r, false );
    EXPECT_FALSE( rCopy.isValid() );
    EXPECT_FALSE( rCopy.isDataValid() );
    EXPECT_EQ( rCopy.cells(), 0U );
}

TEST( SingleBandRaster, MoveSemantics )
{
    SingleBandRaster r = SingleBandRaster( TEST_DATA_DSM );
    ASSERT_TRUE( r.isValid() );

    const double valueBeforeMove = r.value( 0, 0 );

    SingleBandRaster rMoved = std::move( r );
    EXPECT_TRUE( rMoved.isValid() );
    EXPECT_TRUE( rMoved.isDataValid() );
    EXPECT_DOUBLE_EQ( rMoved.value( 0, 0 ), valueBeforeMove );

    EXPECT_FALSE( r.isValid() );
    EXPECT_FALSE( r.isDataValid() );

    SingleBandRaster rAssigned;
    rAssigned = std::move( rMoved );
    EXPECT_TRUE( rAssigned.isValid() );
    EXPECT_DOUBLE_EQ( rAssigned.value( 0, 0 ), valueBeforeMove );
    EXPECT_FALSE( rMoved.isValid() );
}

TEST( SingleBandRaster, ByteRaster )
{
    SingleBandRaster r = SingleBandRaster( TEST_DATA_DSM_BYTE );
    ASSERT_TRUE( r.isValid() );
    ASSERT_TRUE( r.isDataValid() );
    ASSERT_EQ( r.gdalDataType(), GDALDataType::GDT_Byte );

    EXPECT_DOUBLE_EQ( r.noData(), 0 );
    EXPECT_DOUBLE_EQ( r.value( 0, 0 ), 153 );

    for ( std::size_t i = 0; i < r.cells(); i++ )
    {
        EXPECT_GE( r.value( i ), 0 );
        EXPECT_LE( r.value( i ), 255 );
    }

    std::string resultFile = (std::string)TEST_DATA_RESULTS_DIR + "/dsm_byte_saved.tif";
    ASSERT_TRUE( r.saveFile( resultFile ) );

    SingleBandRaster rSaved = SingleBandRaster( resultFile );
    ASSERT_TRUE( rSaved.isDataValid() );
    EXPECT_EQ( rSaved.gdalDataType(), GDALDataType::GDT_Byte );
    EXPECT_TRUE( r.sameValues( rSaved ) );
}

TEST( SingleBandRaster, WithoutNoDataValue )
{
    SingleBandRaster r = SingleBandRaster( TEST_DATA_DSM_NO_NODATA );
    ASSERT_TRUE( r.isValid() );
    ASSERT_TRUE( r.isDataValid() );

    EXPECT_FALSE( r.hasNoData() );
    EXPECT_TRUE( std::isnan( r.noData() ) );
    EXPECT_FALSE( r.isNoData( 0, 0 ) );
    EXPECT_FALSE( r.isNoData( 174, 222 ) );

    std::string resultFile = (std::string)TEST_DATA_RESULTS_DIR + "/dsm_no_nodata_saved.tif";
    ASSERT_TRUE( r.saveFile( resultFile ) );

    GDALDatasetUniquePtr dataset =
        GDALDatasetUniquePtr( GDALDataset::FromHandle( GDALOpen( resultFile.c_str(), GA_ReadOnly ) ) );
    int hasNoData = 1;
    dataset->GetRasterBand( 1 )->GetNoDataValue( &hasNoData );
    EXPECT_FALSE( hasNoData );
}

TEST_F( SingleBandRasterTest, ValueOutsideRasterIsNoData )
{
    // point slightly left of and above the raster origin, previously the
    // negative row/col truncated towards zero into the edge cells
    EXPECT_TRUE( r.isNoData( -0.25, 10.0 ) );
    EXPECT_TRUE( r.isNoData( 10.0, -0.25 ) );
    EXPECT_DOUBLE_EQ( r.valueAt( -336531.9, -1189032.0 ), r.noData() );
}

TEST( SingleBandRaster, ReadDataAsDefinedType )
{
    SingleBandRaster r = SingleBandRaster( TEST_DATA_DSM, GDALDataType::GDT_Int16 );
    ASSERT_EQ( r.value( 0, 0 ), 1011 );

    r = SingleBandRaster( TEST_DATA_DSM, GDALDataType::GDT_Float64 );
    EXPECT_DOUBLE_EQ( r.value( 0, 0 ), 1010.5443115234375 );
}

TEST( SingleBandRaster, SameCRS )
{
    SingleBandRaster r = SingleBandRaster( (std::string)TEST_DATA_DIR + "/dsm.tif" );
    SingleBandRaster rInt = SingleBandRaster( (std::string)TEST_DATA_DIR + "/dsm_int32.tif" );
    SingleBandRaster rWGS84 = SingleBandRaster( (std::string)TEST_DATA_DIR + "/dsm_4326.tif" );

    ASSERT_TRUE( r.sameCrs( rInt ) );
    ASSERT_FALSE( r.sameCrs( rWGS84 ) );
}

TEST( SingleBandRaster, SameDataType )
{
    SingleBandRaster r = SingleBandRaster( (std::string)TEST_DATA_DIR + "/dsm.tif" );
    SingleBandRaster rInt = SingleBandRaster( (std::string)TEST_DATA_DIR + "/dsm_int32.tif" );
    SingleBandRaster rWGS84 = SingleBandRaster( (std::string)TEST_DATA_DIR + "/dsm_4326.tif" );

    ASSERT_TRUE( r.sameDataType( rWGS84 ) );
    ASSERT_FALSE( r.sameDataType( rInt ) );
}

TEST( SingleBandRaster, SameDimensions )
{
    SingleBandRaster r = SingleBandRaster( (std::string)TEST_DATA_DIR + "/dsm.tif" );
    SingleBandRaster rInt = SingleBandRaster( (std::string)TEST_DATA_DIR + "/dsm_int32.tif" );
    SingleBandRaster rWGS84 = SingleBandRaster( (std::string)TEST_DATA_DIR + "/dsm_4326.tif" );

    ASSERT_FALSE( r.sameDimensions( rWGS84 ) );
    ASSERT_TRUE( r.sameDimensions( rInt ) );
}

TEST( SingleBandRaster, SameValues )
{
    SingleBandRaster r = SingleBandRaster( (std::string)TEST_DATA_DIR + "/dsm.tif" );
    SingleBandRaster rInt = SingleBandRaster( (std::string)TEST_DATA_DIR + "/dsm_int32.tif" );
    SingleBandRaster rDouble = SingleBandRaster( (std::string)TEST_DATA_DIR + "/dsm_float64.tif" );

    ASSERT_FALSE( r.sameValues( rInt ) );
}

TEST( SingleBandRaster, SameGeotransform )
{
    SingleBandRaster r = SingleBandRaster( (std::string)TEST_DATA_DIR + "/dsm.tif" );
    SingleBandRaster rInt = SingleBandRaster( (std::string)TEST_DATA_DIR + "/dsm_int32.tif" );
    SingleBandRaster rWGS84 = SingleBandRaster( (std::string)TEST_DATA_DIR + "/dsm_4326.tif" );

    ASSERT_TRUE( r.sameGeotransform( rInt ) );
    ASSERT_FALSE( r.sameGeotransform( rWGS84 ) );
}

TEST_F( SingleBandRasterTest, NullSharedPtrPointSafety )
{
    std::shared_ptr<OGRPoint> nullPoint;

    const auto [row, col] = r.transformCoordinatesToRaster( nullPoint );
    EXPECT_TRUE( std::isnan( row ) );
    EXPECT_TRUE( std::isnan( col ) );

    const auto [x, y] = r.transformCoordinatesToWorld( nullPoint );
    EXPECT_TRUE( std::isnan( x ) );
    EXPECT_TRUE( std::isnan( y ) );

    EXPECT_FALSE( r.isInside( nullPoint ) );
}

TEST( SingleBandRaster, IntegerRetypeNoNoDataAndClamping )
{
    SingleBandRaster noNoData( TEST_DATA_DSM_NO_NODATA );
    ASSERT_TRUE( noNoData.isValid() );
    ASSERT_FALSE( noNoData.hasNoData() );

    SingleBandRaster intCopy( noNoData, GDALDataType::GDT_Int16, false );
    ASSERT_TRUE( intCopy.isValid() );
    ASSERT_TRUE( intCopy.isDataValid() );
    EXPECT_FALSE( std::isnan( intCopy.value( 0, 0 ) ) );
    EXPECT_DOUBLE_EQ( intCopy.value( 0, 0 ), 0.0 );

    SingleBandRaster byteRaster( TEST_DATA_DSM_BYTE );
    byteRaster.writeValue( 0, 0, -10.4 );
    EXPECT_DOUBLE_EQ( byteRaster.value( 0, 0 ), 0.0 );
    byteRaster.writeValue( 0, 0, 300.7 );
    EXPECT_DOUBLE_EQ( byteRaster.value( 0, 0 ), 255.0 );
    byteRaster.writeValue( 0, 0, 42.6 );
    EXPECT_DOUBLE_EQ( byteRaster.value( 0, 0 ), 43.0 );
}

TEST( SingleBandRaster, SaveFileValidationAndCreateCopy )
{
    const auto tempDir = std::filesystem::temp_directory_path();
    const auto invalidPath = tempDir / "simplerasters_should_not_exist.tif";
    std::filesystem::remove( invalidPath );

    SingleBandRaster invalid;
    EXPECT_FALSE( invalid.saveFile( invalidPath.string() ) );
    EXPECT_FALSE( invalid.error().empty() );
    EXPECT_FALSE( std::filesystem::exists( invalidPath ) );

    SingleBandRaster byteRaster( TEST_DATA_DSM_BYTE );
    ASSERT_TRUE( byteRaster.isValid() );

    EXPECT_FALSE( byteRaster.saveFile( invalidPath.string(), "NonExistentDriver" ) );
    EXPECT_FALSE( byteRaster.error().empty() );

    // PNG only supports CreateCopy (not Create)
    const auto pngPath = tempDir / "simplerasters_createcopy_test.png";
    std::filesystem::remove( pngPath );
    EXPECT_TRUE( byteRaster.saveFile( pngPath.string(), "PNG" ) ) << byteRaster.error();
    EXPECT_TRUE( std::filesystem::exists( pngPath ) );

    SingleBandRaster reloaded( pngPath.string() );
    ASSERT_TRUE( reloaded.isValid() );
    EXPECT_TRUE( byteRaster.sameValues( reloaded ) );

    std::filesystem::remove( pngPath );
    std::filesystem::remove( pngPath.string() + ".aux.xml" );
}

TEST( SingleBandRaster, SameValuesRequiresValidAndSameDimensions )
{
    SingleBandRaster empty1;
    SingleBandRaster empty2;
    EXPECT_FALSE( empty1.sameValues( empty2 ) );

    SingleBandRaster r( TEST_DATA_DSM );
    SingleBandRaster rDifferentSize( TEST_DATA_DSM_NON_RECTANGULAR );
    EXPECT_FALSE( r.sameValues( rDifferentSize ) );
    EXPECT_FALSE( rDifferentSize.sameValues( r ) );
    EXPECT_FALSE( empty1.sameValues( r ) );
    EXPECT_FALSE( r.sameValues( empty1 ) );
}

TEST( SingleBandRaster, ConstructFromScratch )
{
    OGRSpatialReference crs;
    crs.importFromEPSG( 5514 );
    const std::array<double, 6> gt = { 100.0, 2.0, 0.0, 200.0, 0.0, -2.0 };

    SingleBandRaster r( 5, 10, gt, crs, GDALDataType::GDT_Float32, -9999.0 );
    ASSERT_TRUE( r.isValid() );
    ASSERT_TRUE( r.isDataValid() );
    EXPECT_EQ( r.height(), 5 );
    EXPECT_EQ( r.width(), 10 );
    EXPECT_EQ( r.cells(), 50U );
    EXPECT_EQ( r.gdalDataType(), GDALDataType::GDT_Float32 );
    EXPECT_TRUE( r.hasNoData() );
    EXPECT_DOUBLE_EQ( r.noData(), -9999.0 );
    EXPECT_TRUE( r.isNoData( 0, 0 ) );
    EXPECT_TRUE( r.isProjected() );

    r.writeValue( 2, 3, 42.5 );
    EXPECT_DOUBLE_EQ( r.value( 2, 3 ), 42.5 );

    const auto path = std::filesystem::temp_directory_path() / "simplerasters_from_scratch.tif";
    std::filesystem::remove( path );
    ASSERT_TRUE( r.saveFile( path.string() ) );

    SingleBandRaster reloaded( path.string() );
    ASSERT_TRUE( reloaded.isValid() );
    EXPECT_TRUE( r.sameDimensions( reloaded ) );
    EXPECT_TRUE( r.sameGeotransform( reloaded ) );
    EXPECT_TRUE( r.sameCrs( reloaded ) );
    EXPECT_TRUE( r.sameDataType( reloaded ) );
    EXPECT_TRUE( r.sameValues( reloaded ) );
    std::filesystem::remove( path );

    // Without nodata value on an integer raster -> prefilled with 0.0
    SingleBandRaster intRaster( 3, 4, gt, crs, GDALDataType::GDT_Int16 );
    ASSERT_TRUE( intRaster.isValid() );
    EXPECT_FALSE( intRaster.hasNoData() );
    EXPECT_DOUBLE_EQ( intRaster.value( 0, 0 ), 0.0 );

    // Invalid dimensions or unknown data type
    SingleBandRaster badDims( 0, 5, gt, crs, GDALDataType::GDT_Float32 );
    EXPECT_FALSE( badDims.isValid() );
    EXPECT_FALSE( badDims.error().empty() );

    SingleBandRaster badType( 5, 5, gt, crs, GDALDataType::GDT_Unknown );
    EXPECT_FALSE( badType.isValid() );
    EXPECT_FALSE( badType.error().empty() );
}

TEST( SingleBandRaster, FilesystemPathSupport )
{
    const std::filesystem::path inputPath = std::filesystem::path( TEST_DATA_DIR ) / "dsm.tif";
    SingleBandRaster r( inputPath );
    ASSERT_TRUE( r.isValid() );

    const std::filesystem::path outputPath = std::filesystem::temp_directory_path() / "simplerasters_fs_path.tif";
    std::filesystem::remove( outputPath );
    ASSERT_TRUE( r.saveFile( outputPath ) );

    ProjectedSquareCellRaster reloaded( outputPath );
    ASSERT_TRUE( reloaded.isValid() );
    EXPECT_TRUE( r.sameValues( reloaded ) );

    std::filesystem::remove( outputPath );
}

TEST_F( SingleBandRasterTest, TryValue )
{
    // Valid cell by int, double, index, and world coordinates
    const auto vInt = r.tryValue( 0, 0 );
    ASSERT_TRUE( vInt.has_value() );
    EXPECT_DOUBLE_EQ( *vInt, 1010.5443115234375 );

    const auto vDouble = r.tryValue( 0.5, 0.5 );
    ASSERT_TRUE( vDouble.has_value() );
    EXPECT_DOUBLE_EQ( *vDouble, *vInt );

    const auto vIdx = r.tryValue( static_cast<std::size_t>( 0 ) );
    ASSERT_TRUE( vIdx.has_value() );
    EXPECT_DOUBLE_EQ( *vIdx, *vInt );

    const auto vWorld = r.tryValueAt( -336531.4064, -1189032.2883 );
    ASSERT_TRUE( vWorld.has_value() );
    EXPECT_DOUBLE_EQ( *vWorld, *vInt );

    // NoData cell returns std::nullopt
    EXPECT_FALSE( r.tryValue( 174, 222 ).has_value() );
    EXPECT_FALSE( r.tryValueAt( -336308.7447, -1189206.9638 ).has_value() );

    // Out-of-bounds returns std::nullopt
    EXPECT_FALSE( r.tryValue( -1, 0 ).has_value() );
    EXPECT_FALSE( r.tryValue( -0.25, 0.0 ).has_value() );
    EXPECT_FALSE( r.tryValue( r.cells() ).has_value() );
    EXPECT_FALSE( r.tryValueAt( -336580.82, -1189006.49 ).has_value() );
    EXPECT_DOUBLE_EQ( r.tryValue( -1, 0 ).value_or( -1.0 ), -1.0 );

    // Invalid/empty raster returns std::nullopt
    SingleBandRaster empty;
    EXPECT_FALSE( empty.tryValue( 0, 0 ).has_value() );
    EXPECT_FALSE( empty.tryValue( static_cast<std::size_t>( 0 ) ).has_value() );

    // Raster without NoData value returns value for valid cells, nullopt out-of-bounds
    SingleBandRaster noNoData( TEST_DATA_DSM_NO_NODATA );
    EXPECT_TRUE( noNoData.tryValue( 0, 0 ).has_value() );
    EXPECT_FALSE( noNoData.tryValue( -1, 0 ).has_value() );
}

TEST_F( SingleBandRasterTest, DataSpan )
{
    const std::span<const double> buf = r.data();
    ASSERT_EQ( buf.size(), r.cells() );
    EXPECT_DOUBLE_EQ( buf[0], r.value( 0, 0 ) );
    EXPECT_DOUBLE_EQ( buf[r.cells() - 1], r.value( r.height() - 1, r.width() - 1 ) );

    SingleBandRaster empty;
    EXPECT_TRUE( empty.data().empty() );
}

int main( int argc, char **argv )
{
    testing::InitGoogleTest( &argc, argv );
    return RUN_ALL_TESTS();
}