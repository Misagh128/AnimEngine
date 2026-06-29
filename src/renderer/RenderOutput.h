#pragma once
#include <string>

enum class OutputFormat { PNG };

struct RenderOutput {
    int          resX       = 1920;
    int          resY       = 1080;
    int          frameRate  = 24;
    std::string  outputPath;
    OutputFormat format     = OutputFormat::PNG;
};
