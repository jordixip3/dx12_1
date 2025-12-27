// MUST BE LINE 1: Precompiled Header
#include "pch.h"

#include "..\Common\DirectXHelper.h"
#include "SampleFpsTextRenderer.h"

using namespace dx12_1;
using namespace Microsoft::WRL;

SampleFpsTextRenderer::SampleFpsTextRenderer(
    const std::shared_ptr<DX::DeviceResources> &deviceResources)
    : m_deviceResources(deviceResources) {
  CreateDeviceDependentResources();
}

void SampleFpsTextRenderer::CreateDeviceDependentResources() {
  DX::ThrowIfFailed(
      m_deviceResources->GetD2DDeviceContext()->CreateSolidColorBrush(
          D2D1::ColorF(D2D1::ColorF::White), &m_whiteBrush));
  DX::ThrowIfFailed(m_deviceResources->GetD2DFactory()->CreateDrawingStateBlock(
      &m_stateBlock));
  DX::ThrowIfFailed(m_deviceResources->GetDWriteFactory()->CreateTextFormat(
      L"Segoe UI", nullptr, DWRITE_FONT_WEIGHT_LIGHT, DWRITE_FONT_STYLE_NORMAL,
      DWRITE_FONT_STRETCH_NORMAL, 32.0f, L"en-US", &m_textFormat));
  DX::ThrowIfFailed(
      m_textFormat->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING));
  DX::ThrowIfFailed(
      m_textFormat->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_NEAR));
}

void SampleFpsTextRenderer::ReleaseDeviceDependentResources() {
  m_whiteBrush.Reset();
  m_stateBlock.Reset();
  m_textLayout.Reset();
}

void SampleFpsTextRenderer::Update(std::wstring text) {
  m_textLayout.Reset();
  DX::ThrowIfFailed(m_deviceResources->GetDWriteFactory()->CreateTextLayout(
      text.c_str(), (UINT32)text.length(), m_textFormat.Get(), 240.0f, 50.0f,
      &m_textLayout));
}

void SampleFpsTextRenderer::Render() {
  ID2D1DeviceContext2 *d2dContext = m_deviceResources->GetD2DDeviceContext();
  ID3D11On12Device *d3d11On12Device = m_deviceResources->GetD3D11On12Device();
  ID3D11Resource *wrappedResource = m_deviceResources->GetD3D11RenderTarget();

  d2dContext->SaveDrawingState(m_stateBlock.Get());

  d3d11On12Device->AcquireWrappedResources(&wrappedResource, 1);

  d2dContext->BeginDraw();
  d2dContext->SetTarget(m_deviceResources->GetD2DTargetBitmap());
  d2dContext->SetTransform(m_deviceResources->GetOrientationTransform2D());
  if (m_textLayout) {
    d2dContext->DrawTextLayout(D2D1::Point2F(10.0f, 10.0f), m_textLayout.Get(),
                               m_whiteBrush.Get());
  }
  HRESULT hr = d2dContext->EndDraw();

  d3d11On12Device->ReleaseWrappedResources(&wrappedResource, 1);
  m_deviceResources->GetD3D11DeviceContext()->Flush();

  if (hr != D2DERR_RECREATE_TARGET) {
    DX::ThrowIfFailed(hr);
  }
  d2dContext->RestoreDrawingState(m_stateBlock.Get());
}
