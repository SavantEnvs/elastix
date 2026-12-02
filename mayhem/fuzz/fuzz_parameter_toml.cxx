// Fuzz elastix's TOML parameter files: itk::ParameterFileParser::ReadParameterFile picks the
// toml++-based reader by the ".toml" extension, so the input is staged under a unique temp
// file name ending in .toml and read through the public API.
#include "itkParameterFileParser.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <unistd.h>

extern "C" int
LLVMFuzzerTestOneInput(const uint8_t * data, size_t size)
{
  const char * tmpdir = std::getenv("TMPDIR");
  std::string  path = (tmpdir && *tmpdir ? std::string(tmpdir) + "/" : std::string()) + "elxfuzzXXXXXX.toml";
  const int    fd = mkstemps(&path[0], 5);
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
    const auto parser = itk::ParameterFileParser::New();
    parser->SetParameterFileName(path);
    parser->ReadParameterFile();
    (void)parser->GetParameterMap();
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
