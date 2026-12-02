// Fuzz an elastix registration run: the first 512 input bytes fill a fixed and a moving 8x8 2D
// float image (fuzzed pixel data reaches the per-image min/max checks, upstream 5948acad), the
// rest is an elastix parameter file (.txt syntax) handed to itk::ElastixRegistrationMethod,
// which drives ElastixMain's component selection, pyramids, samplers, metrics, optimizers and
// transforms. Run time is bounded by the library's own contract: the harness pins
// MaximumNumberOfIterations/NumberOfResolutions small, as a user of a fixed budget would.
#include "itkElastixRegistrationMethod.h"
#include "elxParameterObject.h"
#include "itkParameterFileParser.h"
#include "itkImage.h"
#include "itkMultiThreaderBase.h"

#include <cstdint>
#include <cstring>
#include <string>

using ImageType = itk::Image<float, 2>;

extern "C" int
LLVMFuzzerInitialize(int *, char ***)
{
  itk::MultiThreaderBase::SetGlobalDefaultNumberOfThreads(1);
  return 0;
}

static ImageType::Pointer
MakeImage(const uint8_t * pixels)
{
  auto                image = ImageType::New();
  ImageType::SizeType sz;
  sz.Fill(8);
  image->SetRegions(sz);
  image->Allocate();
  std::memcpy(image->GetBufferPointer(), pixels, 64 * sizeof(float));
  return image;
}

extern "C" int
LLVMFuzzerTestOneInput(const uint8_t * data, size_t size)
{
  constexpr size_t kImageBytes = 64 * sizeof(float);
  if (size < 2 * kImageBytes)
    return -1;
  const std::string text(reinterpret_cast<const char *>(data + 2 * kImageBytes), size - 2 * kImageBytes);
  try
  {
    auto map = itk::ParameterFileParser::ConvertToParameterMap(text);
    map["MaximumNumberOfIterations"] = { "2" };
    map["NumberOfResolutions"] = { "1" };
    map["WriteResultImage"] = { "false" };

    const auto params = elastix::ParameterObject::New();
    params->SetParameterMap(map);

    const auto reg = itk::ElastixRegistrationMethod<ImageType, ImageType>::New();
    reg->SetFixedImage(MakeImage(data));
    reg->SetMovingImage(MakeImage(data + kImageBytes));
    reg->SetParameterObject(params);
    reg->SetLogToConsole(false);
    reg->SetLogToFile(false);
    reg->Update();
  }
  catch (const itk::ExceptionObject &)
  {
  }
  return 0;
}
