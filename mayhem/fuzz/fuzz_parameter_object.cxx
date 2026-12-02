// Fuzz the elastix::ParameterObject public API (what the Python/C++ library users call):
// a parameter map parsed from the input, then a fuzz-chosen sequence of Get/Set/Has/Remove/Add
// calls with fuzzed map indices, keys and values (index range checks: upstream 68a3f680),
// and finally a WriteParameterFile + ReadParameterFile round trip through a temp file.
#include "elxParameterObject.h"
#include "itkParameterFileParser.h"

#include <fuzzer/FuzzedDataProvider.h>

#include <cstdint>
#include <cstdlib>
#include <string>
#include <unistd.h>

extern "C" int
LLVMFuzzerTestOneInput(const uint8_t * data, size_t size)
{
  FuzzedDataProvider fdp(data, size);
  try
  {
    const auto obj = elastix::ParameterObject::New();
    obj->SetParameterMap(itk::ParameterFileParser::ConvertToParameterMap(fdp.ConsumeRandomLengthString(4096)));

    for (int op = 0; op < 32 && fdp.remaining_bytes() > 0; ++op)
    {
      const unsigned    index = fdp.ConsumeIntegralInRange<unsigned>(0, 4);
      const std::string key = fdp.ConsumeRandomLengthString(32);
      try
      {
        switch (fdp.ConsumeIntegralInRange<int>(0, 9))
        {
          case 0: (void)obj->GetParameterMap(index); break;
          case 1: obj->SetParameter(index, key, fdp.ConsumeRandomLengthString(32)); break;
          case 2: obj->SetParameter(key, fdp.ConsumeRandomLengthString(32)); break;
          case 3: (void)obj->GetParameter(index, key); break;
          case 4: (void)obj->HasParameter(index, key); break;
          case 5: obj->RemoveParameter(index, key); break;
          case 6: obj->RemoveParameter(key); break;
          case 7: obj->AddParameterMap(itk::ParameterFileParser::ConvertToParameterMap(fdp.ConsumeRandomLengthString(256))); break;
          case 8: obj->SetParameterMap(index, obj->GetParameterMap(0)); break;
          case 9: (void)elastix::ParameterObject::GetDefaultParameterMap(key, fdp.ConsumeIntegralInRange<unsigned>(0, 6)); break;
        }
      }
      catch (const itk::ExceptionObject &)
      {
      }
    }

    const char * tmpdir = std::getenv("TMPDIR");
    std::string  path = (tmpdir && *tmpdir ? std::string(tmpdir) + "/" : std::string()) + "elxpoXXXXXX.txt";
    const int    fd = mkstemps(&path[0], 4);
    if (fd >= 0)
    {
      close(fd);
      try
      {
        elastix::ParameterObject::WriteParameterFile(obj->GetParameterMap(0), path);
        const auto again = elastix::ParameterObject::New();
        again->ReadParameterFile(path);
      }
      catch (const itk::ExceptionObject &)
      {
      }
      unlink(path.c_str());
    }
  }
  catch (const itk::ExceptionObject &)
  {
  }
  return 0;
}
