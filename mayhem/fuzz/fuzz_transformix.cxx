// Fuzz transformix with an untrusted transform-parameter file (the -tp file): the input is parsed
// by itk::ParameterFileParser::ConvertToParameterMap and handed to itk::TransformixFilter, which
// drives TransformixMain -> ElastixTemplate -> TransformBase/ResamplerBase/interpolator
// ReadFromFile on a fixed 8x8 2D float moving image held in memory. No output directory is set,
// so nothing is written.
#include "itkParameterFileParser.h"
#include "itkTransformixFilter.h"
#include "elxParameterObject.h"
#include "itkImage.h"
#include "itkMultiThreaderBase.h"

#include <cstdint>
#include <string>

using ImageType = itk::Image<float, 2>;

extern "C" int
LLVMFuzzerInitialize(int *, char ***)
{
  itk::MultiThreaderBase::SetGlobalDefaultNumberOfThreads(1);
  return 0;
}

extern "C" int
LLVMFuzzerTestOneInput(const uint8_t * data, size_t size)
{
  const std::string text(reinterpret_cast<const char *>(data), size);
  try
  {
    const auto map = itk::ParameterFileParser::ConvertToParameterMap(text);

    auto image = ImageType::New();
    ImageType::SizeType sz;
    sz.Fill(8);
    image->SetRegions(sz);
    image->Allocate();
    unsigned v = 0;
    for (auto * p = image->GetBufferPointer(); p != image->GetBufferPointer() + 64; ++p)
      *p = static_cast<float>((v++ * 37) % 64);

    const auto params = elastix::ParameterObject::New();
    params->SetParameterMap(map);

    const auto filter = itk::TransformixFilter<ImageType>::New();
    filter->SetMovingImage(image);
    filter->SetTransformParameterObject(params);
    filter->SetLogToConsole(false);
    filter->SetLogToFile(false);
    filter->Update();
  }
  catch (const itk::ExceptionObject &)
  {
  }
  return 0;
}
