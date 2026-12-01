#pragma once

#include <cmath>
#include <filesystem>
#include <iostream>
#include <limits>
#include <sstream>
#include <string>
#include <vector>

#include "gdal.h"
#include "gdal_priv.h"

// registers GDAL drivers once per process
void registerGDAL();

std::vector<std::string> metadata( GDALMajorObject *object );

std::string metadataValue( GDALMajorObject *object, const std::string key );

bool metadataEquals( GDALMajorObject *object, const std::string key, std::string expectedValue );

std::vector<std::string> splitBy( const std::string &input, const char split );

std::string fileFilter( GDALMajorObject *object );

double convertValueForDataType( const double value, const GDALDataType dataType );

std::string pathToUtf8( const std::filesystem::path &path );
