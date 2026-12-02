// Fuzz transformix's point-set file reader (the -def file): itk::TransformixInputPointFileReader
// parses an "index"/"point" header, a point count and the coordinates, reached through
// TransformBase::TransformPoints. The input is staged as a unique temp file (under $TMPDIR, else
// the writable cwd) and handed to itk::TransformixFilter::SetFixedPointSetFileName together with a
// fixed translation transform-parameter map and a fixed 8x8 moving image (the filter's primary
// input, which ITK requires to be set). TransformixFilter sets the output directory to "."
// itself and writes outputpoints.txt there; it is overwritten by every input.
#include "itkParameterFileParser.h"
#include "itkTransformixFilter.h"
#include "elxParameterObject.h"
#include "itkImage.h"
#include "itkMultiThreaderBase.h"

#include <cstdint>
#include <cstdlib>
#include <exception>
#include <string>
#include <unistd.h>

using ImageType = itk::Image<float, 2>;

static const char kTransformParameters[] = R"TP(
(Transform "TranslationTransform")
(NumberOfParameters 2)
(TransformParameters 1.5 -2)
(InitialTransformParameterFileName "NoInitialTransform")
(HowToCombineTransforms "Compose")
(FixedImageDimension 2)
(MovingImageDimension 2)
(FixedInternalImagePixelType "float")
(MovingInternalImagePixelType "float")
(Size 8 8)
(Index 0 0)
(Spacing 1 1)
(Origin 0 0)
(Direction 1 0 0 1)
(UseDirectionCosines "true")
(ResampleInterpolator "FinalLinearInterpolator")
(Resampler "DefaultResampler")
(DefaultPixelValue 0)
(ResultImagePixelType "float")
)TP";

extern "C" int
LLVMFuzzerInitialize(int *, char ***)
{
  itk::MultiThreaderBase::SetGlobalDefaultNumberOfThreads(1);
  return 0;
}

extern "C" int
LLVMFuzzerTestOneInput(const uint8_t * data, size_t size)
{
  const char * tmpdir = std::getenv("TMPDIR");
  std::string  path = (tmpdir && *tmpdir ? std::string(tmpdir) + "/" : std::string()) + "elxptsXXXXXX.txt";
  const int    fd = mkstemps(&path[0], 4);
  if (fd < 0)
    return 0;
  size_t off = 0;
  while (off < size)
  {
    const ssize_t w = write(fd, data + off, size - off);
    if (w <= 0)
      break;
    off += static_cast<size_t>(w);
  }
  close(fd);

  try
  {
    const auto params = elastix::ParameterObject::New();
    params->SetParameterMap(itk::ParameterFileParser::ConvertToParameterMap(kTransformParameters));

    auto image = ImageType::New();
    ImageType::SizeType sz;
    sz.Fill(8);
    image->SetRegions(sz);
    image->Allocate();
    unsigned v = 0;
    for (auto * p = image->GetBufferPointer(); p != image->GetBufferPointer() + 64; ++p)
      *p = static_cast<float>((v++ * 37) % 64);

    const auto filter = itk::TransformixFilter<ImageType>::New();
    filter->SetMovingImage(image);
    filter->SetFixedPointSetFileName(path);
    filter->SetTransformParameterObject(params);
    filter->SetLogToConsole(false);
    filter->SetLogToFile(false);
    filter->Update();
  }
  catch (const itk::ExceptionObject &)
  {
  }
  catch (const std::exception &)
  {
  }
  unlink(path.c_str());
  return 0;
}
