// Fuzz elastix's .txt parameter-file syntax: itk::ParameterFileParser::ConvertToParameterMap
// (the same parser elastix/transformix run on -p/-tp files), then read every key back through
// itk::ParameterMapInterface::ReadParameter as each value type elastix components request.
#include "itkParameterFileParser.h"
#include "itkParameterMapInterface.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>

extern "C" int
LLVMFuzzerTestOneInput(const uint8_t * data, size_t size)
{
  const std::string text(reinterpret_cast<const char *>(data), size);
  try
  {
    const auto map = itk::ParameterFileParser::ConvertToParameterMap(text);

    const auto iface = std::make_unique<itk::ParameterMapInterface>();
    iface->SetParameterMap(map);
    for (const auto & entry : map)
    {
      const std::string & key = entry.first;
      const unsigned int  n = static_cast<unsigned int>(entry.second.size());
      std::string         warning;
      for (unsigned int i = 0; i <= n && i < 8; ++i)
      {
        int          iv = 0;
        unsigned int uv = 0;
        double       dv = 0.0;
        float        fv = 0.0f;
        bool         bv = false;
        std::string  sv;
        try { iface->ReadParameter(iv, key, i, false, warning); } catch (const itk::ExceptionObject &) {}
        try { iface->ReadParameter(uv, key, i, false, warning); } catch (const itk::ExceptionObject &) {}
        try { iface->ReadParameter(dv, key, i, false, warning); } catch (const itk::ExceptionObject &) {}
        try { iface->ReadParameter(fv, key, i, false, warning); } catch (const itk::ExceptionObject &) {}
        try { iface->ReadParameter(bv, key, i, false, warning); } catch (const itk::ExceptionObject &) {}
        try { iface->ReadParameter(sv, key, i, false, warning); } catch (const itk::ExceptionObject &) {}
      }
      // The range overload writes into a caller-sized vector (as elastix components call it).
      std::vector<double> dvec(n);
      try { iface->ReadParameter(dvec, key, 0, n == 0 ? 0 : n - 1, false, warning); } catch (const itk::ExceptionObject &) {}
    }
  }
  catch (const itk::ExceptionObject &)
  {
  }
  return 0;
}
