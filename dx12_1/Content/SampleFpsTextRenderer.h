#pragma once

#include "..\Common\DeviceResources.h"
#include <d2d1_3.h>
#include <dwrite_3.h>
#include <string>
#include <wrl/client.h>


namespace dx12_1 {
class SampleFpsTextRenderer {
public:
  SampleFpsTextRenderer(
      const std::shared_ptr<DX::DeviceResources> &deviceResources);
  void CreateDeviceDependentResources();
  void ReleaseDeviceDependentResources();
  void Update(std::wstring text);
  void Render();

private:
  // Puntero almacenado en caché para los recursos del dispositivo.
  std::shared_ptr<DX::DeviceResources> m_deviceResources;

  // Recursos de Direct2D.
  Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> m_whiteBrush;
  Microsoft::WRL::ComPtr<ID2D1DrawingStateBlock1> m_stateBlock;

  // Recursos de DirectWrite.
  Microsoft::WRL::ComPtr<IDWriteTextFormat> m_textFormat;
  Microsoft::WRL::ComPtr<IDWriteTextLayout> m_textLayout;
};
} // namespace dx12_1
