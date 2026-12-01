#include <filesystem>
#include <string>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "simplerasters.h"

#include "testsettings.h"

using ::testing::HasSubstr;

TEST( ProjectedSquareCellRaster, NotExistingFile )
{
    ProjectedSquareCellRaster r = ProjectedSquareCellRaster( (std::string)TEST_DATA_DIR + "/dsm_error.tif" );
    ASSERT_FALSE( r.isValid() );
    ASSERT_FALSE( r.isDataValid() );
    ASSERT_THAT( r.error(), HasSubstr( "No such file or directory" ) );
}

TEST( ProjectedSquareCellRaster, NonRectangular )
{
    ProjectedSquareCellRaster r = ProjectedSquareCellRaster( TEST_DATA_DSM_NON_RECTANGULAR );
    ASSERT_FALSE( r.isValid() );
    ASSERT_FALSE( r.isDataValid() );
    ASSERT_THAT( r.error(), HasSubstr( "Non square cells not allowed" ) );
}

TEST( ProjectedSquareCellRaster, NotProjected )
{
    ProjectedSquareCellRaster r = ProjectedSquareCellRaster( TEST_DATA_DSM_4326 );
    ASSERT_FALSE( r.isValid() );
    ASSERT_FALSE( r.isDataValid() );
    ASSERT_THAT( r.error(), HasSubstr( "Raster is not projected" ) );
}

TEST( ProjectedSquareCellRaster, FromSingleBandRaster )
{
    SingleBandRaster rSingleBand = SingleBandRaster( TEST_DATA_DSM );
    ProjectedSquareCellRaster r = ProjectedSquareCellRaster( rSingleBand );
    ASSERT_TRUE( r.isValid() );
}

TEST( ProjectedSquareCellRaster, Type )
{
    if ( atoi( GDALVersionInfo( "VERSION_NUM" ) ) > GDAL_COMPUTE_VERSION( 3, 7, 0 ) )
    {
        std::string resultFile = ( std::filesystem::temp_directory_path() / "dsm_int_64.tif" ).string();
        GDALDataType dataType = GDALDataType::GDT_Int64;

        ProjectedSquareCellRaster r = ProjectedSquareCellRaster( TEST_DATA_DSM, dataType );
        ASSERT_TRUE( r.isValid() );
        ASSERT_EQ( r.gdalDataType(), dataType );
        r.saveFile( resultFile );

        GDALDatasetUniquePtr dataset =
            GDALDatasetUniquePtr( GDALDataset::FromHandle( GDALOpen( resultFile.c_str(), GA_ReadOnly ) ) );

        ASSERT_EQ( dataset->GetRasterBand( 1 )->GetRasterDataType(), dataType );
    }
}

TEST( ProjectedSquareCellRaster, ConstructFromScratch )
{
    OGRSpatialReference projectedCrs;
    projectedCrs.importFromEPSG( 5514 );
    const std::array<double, 6> squareGt = { 0.0, 5.0, 0.0, 100.0, 0.0, -5.0 };

    ProjectedSquareCellRaster valid( 4, 4, squareGt, projectedCrs, GDALDataType::GDT_Float32, -9999.0 );
    EXPECT_TRUE( valid.isValid() );
    EXPECT_TRUE( valid.isDataValid() );
    EXPECT_TRUE( valid.hasSquareCells() );
    EXPECT_TRUE( valid.isProjected() );
    EXPECT_DOUBLE_EQ( valid.cellSize(), 5.0 );

    const std::array<double, 6> nonSquareGt = { 0.0, 5.0, 0.0, 100.0, 0.0, -10.0 };
    ProjectedSquareCellRaster nonSquare( 4, 4, nonSquareGt, projectedCrs, GDALDataType::GDT_Float32 );
    EXPECT_FALSE( nonSquare.isValid() );
    EXPECT_THAT( nonSquare.error(), HasSubstr( "Non square cells not allowed" ) );

    OGRSpatialReference geoCrs;
    geoCrs.importFromEPSG( 4326 );
    ProjectedSquareCellRaster notProjected( 4, 4, squareGt, geoCrs, GDALDataType::GDT_Float32 );
    EXPECT_FALSE( notProjected.isValid() );
    EXPECT_THAT( notProjected.error(), HasSubstr( "Raster is not projected" ) );
}

int main( int argc, char **argv )
{
    testing::InitGoogleTest( &argc, argv );
    return RUN_ALL_TESTS();
}