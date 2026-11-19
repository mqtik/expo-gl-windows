#include "pch.h"

#include "GLContext.h"

#include <wincodec.h>

#include <stdexcept>
#include <vector>

namespace winrt::ExpoGLWindows {

static std::wstring SnapshotDirectory() {
  wchar_t tempPath[MAX_PATH + 1] = {};
  GetTempPathW(MAX_PATH + 1, tempPath);
  std::wstring directory = std::wstring(tempPath) + L"ExpoGL\\";
  CreateDirectoryW(directory.c_str(), nullptr);
  return directory;
}

static std::string FileUri(const std::wstring &path) {
  std::string utf8 = winrt::to_string(path);
  std::string uri = "file:///";
  for (char c : utf8) {
    if (c == '\\') {
      uri.push_back('/');
    } else if (c == ' ') {
      uri += "%20";
    } else {
      uri.push_back(c);
    }
  }
  return uri;
}

std::string EncodeSnapshot(const uint8_t *topDownRgba, int32_t width, int32_t height, const SnapshotOptions &options) {
  bool png = options.format == "png";
  size_t stride = static_cast<size_t>(width) * 4;
  std::vector<uint8_t> bgra(stride * height);
  for (size_t i = 0; i < bgra.size(); i += 4) {
    bgra[i] = topDownRgba[i + 2];
    bgra[i + 1] = topDownRgba[i + 1];
    bgra[i + 2] = topDownRgba[i];
    bgra[i + 3] = topDownRgba[i + 3];
  }

  winrt::com_ptr<IWICImagingFactory> factory;
  winrt::check_hresult(
      CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(factory.put())));

  winrt::com_ptr<IWICBitmap> bitmap;
  winrt::check_hresult(factory->CreateBitmapFromMemory(
      width,
      height,
      GUID_WICPixelFormat32bppBGRA,
      static_cast<UINT>(stride),
      static_cast<UINT>(bgra.size()),
      bgra.data(),
      bitmap.put()));

  GUID guid{};
  winrt::check_hresult(CoCreateGuid(&guid));
  wchar_t guidText[40] = {};
  StringFromGUID2(guid, guidText, ARRAYSIZE(guidText));
  std::wstring name(guidText + 1, guidText + wcslen(guidText) - 1);
  std::wstring path = SnapshotDirectory() + name + (png ? L".png" : L".jpg");

  winrt::com_ptr<IWICStream> stream;
  winrt::check_hresult(factory->CreateStream(stream.put()));
  winrt::check_hresult(stream->InitializeFromFilename(path.c_str(), GENERIC_WRITE));

  winrt::com_ptr<IWICBitmapEncoder> encoder;
  winrt::check_hresult(
      factory->CreateEncoder(png ? GUID_ContainerFormatPng : GUID_ContainerFormatJpeg, nullptr, encoder.put()));
  winrt::check_hresult(encoder->Initialize(stream.get(), WICBitmapEncoderNoCache));

  winrt::com_ptr<IWICBitmapFrameEncode> frame;
  winrt::com_ptr<IPropertyBag2> properties;
  winrt::check_hresult(encoder->CreateNewFrame(frame.put(), properties.put()));
  if (!png) {
    PROPBAG2 option{};
    option.pstrName = const_cast<LPOLESTR>(L"ImageQuality");
    VARIANT quality{};
    quality.vt = VT_R4;
    quality.fltVal = static_cast<float>(std::clamp(options.compress, 0.0, 1.0));
    properties->Write(1, &option, &quality);
  }
  winrt::check_hresult(frame->Initialize(properties.get()));
  winrt::check_hresult(frame->SetSize(width, height));
  winrt::check_hresult(frame->WriteSource(bitmap.get(), nullptr));
  winrt::check_hresult(frame->Commit());
  winrt::check_hresult(encoder->Commit());
  return FileUri(path);
}

} // namespace winrt::ExpoGLWindows
