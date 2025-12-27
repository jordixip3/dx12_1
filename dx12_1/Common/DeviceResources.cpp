// MUST BE LINE 1: Precompiled Header
#include "pch.h"

#include "DeviceResources.h"
#include "DirectXHelper.h"

using namespace DirectX;
using namespace Microsoft::WRL;
using namespace Windows::Foundation;
using namespace Windows::Graphics::Display;
using namespace Windows::UI::Core;
using namespace Windows::UI::Xaml::Controls;
using namespace Platform;

namespace DisplayMetrics {
static const bool SupportHighResolutions = false;
static const float DpiThreshold = 192.0f;
static const float WidthThreshold = 1920.0f;
static const float HeightThreshold = 1080.0f;
} // namespace DisplayMetrics

namespace ScreenRotation {
static const XMFLOAT4X4 Rotation0(1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f,
                                  0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f,
                                  0.0f, 1.0f);
static const XMFLOAT4X4 Rotation90(0.0f, 1.0f, 0.0f, 0.0f, -1.0f, 0.0f, 0.0f,
                                   0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f,
                                   0.0f, 1.0f);
static const XMFLOAT4X4 Rotation180(-1.0f, 0.0f, 0.0f, 0.0f, 0.0f, -1.0f, 0.0f,
                                    0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f,
                                    0.0f, 1.0f);
static const XMFLOAT4X4 Rotation270(0.0f, -1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f,
                                    0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f,
                                    0.0f, 1.0f);
} // namespace ScreenRotation

DX::DeviceResources::DeviceResources(DXGI_FORMAT backBufferFormat,
                                     DXGI_FORMAT depthBufferFormat)
    : m_currentFrame(0), m_screenViewport(), m_rtvDescriptorSize(0),
      m_fenceEvent(0), m_backBufferFormat(backBufferFormat),
      m_depthBufferFormat(depthBufferFormat), m_fenceValues{},
      m_d3dRenderTargetSize(), m_outputSize(), m_logicalSize(),
      m_nativeOrientation(DisplayOrientations::None),
      m_currentOrientation(DisplayOrientations::None), m_dpi(-1.0f),
      m_effectiveDpi(-1.0f), m_deviceRemoved(false) {
  CreateDeviceIndependentResources();
  CreateDeviceResources();
}

void DX::DeviceResources::CreateDeviceIndependentResources() {
  D2D1_FACTORY_OPTIONS options;
  ZeroMemory(&options, sizeof(D2D1_FACTORY_OPTIONS));
#if defined(_DEBUG)
  options.debugLevel = D2D1_DEBUG_LEVEL_INFORMATION;
#endif
  DX::ThrowIfFailed(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,
                                      __uuidof(ID2D1Factory3), &options,
                                      &m_d2dFactory));
  DX::ThrowIfFailed(DWriteCreateFactory(
      DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory3), &m_dwriteFactory));
}

void DX::DeviceResources::CreateDeviceResources() {
#if defined(_DEBUG)
  {
    ComPtr<ID3D12Debug> debugController;
    if (SUCCEEDED(D3D12GetDebugInterface(IID_PPV_ARGS(&debugController)))) {
      debugController->EnableDebugLayer();
    }
  }
#endif
  DX::ThrowIfFailed(CreateDXGIFactory1(IID_PPV_ARGS(&m_dxgiFactory)));
  ComPtr<IDXGIAdapter1> adapter;
  GetHardwareAdapter(&adapter);
  HRESULT hr = D3D12CreateDevice(adapter.Get(), D3D_FEATURE_LEVEL_11_0,
                                 IID_PPV_ARGS(&m_d3dDevice));
#if defined(_DEBUG)
  if (FAILED(hr)) {
    ComPtr<IDXGIAdapter> warpAdapter;
    DX::ThrowIfFailed(
        m_dxgiFactory->EnumWarpAdapter(IID_PPV_ARGS(&warpAdapter)));
    hr = D3D12CreateDevice(warpAdapter.Get(), D3D_FEATURE_LEVEL_11_0,
                           IID_PPV_ARGS(&m_d3dDevice));
  }
#endif
  DX::ThrowIfFailed(hr);
  D3D12_COMMAND_QUEUE_DESC queueDesc = {};
  queueDesc.Flags = D3D12_COMMAND_QUEUE_FLAG_NONE;
  queueDesc.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
  DX::ThrowIfFailed(m_d3dDevice->CreateCommandQueue(
      &queueDesc, IID_PPV_ARGS(&m_commandQueue)));
  NAME_D3D12_OBJECT(m_commandQueue);
  D3D12_DESCRIPTOR_HEAP_DESC rtvHeapDesc = {};
  rtvHeapDesc.NumDescriptors = c_frameCount;
  rtvHeapDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
  rtvHeapDesc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_NONE;
  DX::ThrowIfFailed(m_d3dDevice->CreateDescriptorHeap(
      &rtvHeapDesc, IID_PPV_ARGS(&m_rtvHeap)));
  NAME_D3D12_OBJECT(m_rtvHeap);
  m_rtvDescriptorSize = m_d3dDevice->GetDescriptorHandleIncrementSize(
      D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
  D3D12_DESCRIPTOR_HEAP_DESC dsvHeapDesc = {};
  dsvHeapDesc.NumDescriptors = 1;
  dsvHeapDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_DSV;
  dsvHeapDesc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_NONE;
  DX::ThrowIfFailed(m_d3dDevice->CreateDescriptorHeap(
      &dsvHeapDesc, IID_PPV_ARGS(&m_dsvHeap)));
  NAME_D3D12_OBJECT(m_dsvHeap);
  for (UINT n = 0; n < c_frameCount; n++) {
    DX::ThrowIfFailed(m_d3dDevice->CreateCommandAllocator(
        D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&m_commandAllocators[n])));
  }
  DX::ThrowIfFailed(m_d3dDevice->CreateFence(m_fenceValues[m_currentFrame],
                                             D3D12_FENCE_FLAG_NONE,
                                             IID_PPV_ARGS(&m_fence)));
  m_fenceValues[m_currentFrame]++;
  m_fenceEvent = CreateEvent(nullptr, FALSE, FALSE, nullptr);
  if (m_fenceEvent == nullptr) {
    DX::ThrowIfFailed(HRESULT_FROM_WIN32(GetLastError()));
  }
  ComPtr<ID3D11Device> d3d11Device;
  DX::ThrowIfFailed(D3D11On12CreateDevice(
      m_d3dDevice.Get(), D3D11_CREATE_DEVICE_BGRA_SUPPORT, nullptr, 0,
      reinterpret_cast<IUnknown **>(m_commandQueue.GetAddressOf()), 1, 0,
      &d3d11Device, &m_d3d11DeviceContext, nullptr));
  DX::ThrowIfFailed(d3d11Device.As(&m_d3d11On12Device));
  ComPtr<IDXGIDevice3> dxgiDevice;
  DX::ThrowIfFailed(m_d3d11On12Device.As(&dxgiDevice));
  DX::ThrowIfFailed(m_d2dFactory->CreateDevice(dxgiDevice.Get(), &m_d2dDevice));
  DX::ThrowIfFailed(m_d2dDevice->CreateDeviceContext(
      D2D1_DEVICE_CONTEXT_OPTIONS_NONE, &m_d2dContext));
}

void DX::DeviceResources::CreateWindowSizeDependentResources() {
  WaitForGpu();
  for (UINT n = 0; n < c_frameCount; n++) {
    m_renderTargets[n] = nullptr;
    m_fenceValues[n] = m_fenceValues[m_currentFrame];
  }
  UpdateRenderTargetSize();
  DXGI_MODE_ROTATION displayRotation = ComputeDisplayRotation();
  bool swapDimensions = displayRotation == DXGI_MODE_ROTATION_ROTATE90 ||
                        displayRotation == DXGI_MODE_ROTATION_ROTATE270;
  m_d3dRenderTargetSize.Width =
      swapDimensions ? m_outputSize.Height : m_outputSize.Width;
  m_d3dRenderTargetSize.Height =
      swapDimensions ? m_outputSize.Width : m_outputSize.Height;
  UINT backBufferWidth = lround(m_d3dRenderTargetSize.Width);
  UINT backBufferHeight = lround(m_d3dRenderTargetSize.Height);
  if (m_swapChain != nullptr) {
    HRESULT hr = m_swapChain->ResizeBuffers(
        c_frameCount, backBufferWidth, backBufferHeight, m_backBufferFormat, 0);
    if (hr == DXGI_ERROR_DEVICE_REMOVED || hr == DXGI_ERROR_DEVICE_RESET) {
      m_deviceRemoved = true;
      return;
    } else {
      DX::ThrowIfFailed(hr);
    }
  } else {
    DXGI_SCALING scaling = DisplayMetrics::SupportHighResolutions
                               ? DXGI_SCALING_NONE
                               : DXGI_SCALING_STRETCH;
    DXGI_SWAP_CHAIN_DESC1 swapChainDesc = {};
    swapChainDesc.Width = backBufferWidth;
    swapChainDesc.Height = backBufferHeight;
    swapChainDesc.Format = m_backBufferFormat;
    swapChainDesc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    swapChainDesc.BufferCount = c_frameCount;
    swapChainDesc.SampleDesc.Count = 1;
    swapChainDesc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    swapChainDesc.Scaling = scaling;
    ComPtr<IDXGISwapChain1> swapChain;
    DX::ThrowIfFailed(m_dxgiFactory->CreateSwapChainForCoreWindow(
        m_commandQueue.Get(), reinterpret_cast<IUnknown *>(m_window.Get()),
        &swapChainDesc, nullptr, &swapChain));
    DX::ThrowIfFailed(swapChain.As(&m_swapChain));
  }
  switch (displayRotation) {
  case DXGI_MODE_ROTATION_IDENTITY:
    m_orientationTransform3D = ScreenRotation::Rotation0;
    break;
  case DXGI_MODE_ROTATION_ROTATE90:
    m_orientationTransform3D = ScreenRotation::Rotation270;
    break;
  case DXGI_MODE_ROTATION_ROTATE180:
    m_orientationTransform3D = ScreenRotation::Rotation180;
    break;
  case DXGI_MODE_ROTATION_ROTATE270:
    m_orientationTransform3D = ScreenRotation::Rotation90;
    break;
  default:
    throw ref new FailureException();
  }
  DX::ThrowIfFailed(m_swapChain->SetRotation(displayRotation));
  switch (displayRotation) {
  case DXGI_MODE_ROTATION_IDENTITY:
    m_orientationTransform2D = D2D1::Matrix3x2F::Identity();
    break;
  case DXGI_MODE_ROTATION_ROTATE90:
    m_orientationTransform2D =
        D2D1::Matrix3x2F::Rotation(90.0f) *
        D2D1::Matrix3x2F::Translation(m_outputSize.Height, 0.0f);
    break;
  case DXGI_MODE_ROTATION_ROTATE180:
    m_orientationTransform2D =
        D2D1::Matrix3x2F::Rotation(180.0f) *
        D2D1::Matrix3x2F::Translation(m_outputSize.Width, m_outputSize.Height);
    break;
  case DXGI_MODE_ROTATION_ROTATE270:
    m_orientationTransform2D =
        D2D1::Matrix3x2F::Rotation(270.0f) *
        D2D1::Matrix3x2F::Translation(0.0f, m_outputSize.Width);
    break;
  default:
    throw ref new FailureException();
  }
  m_currentFrame = m_swapChain->GetCurrentBackBufferIndex();
  CD3DX12_CPU_DESCRIPTOR_HANDLE rtvDescriptor(
      m_rtvHeap->GetCPUDescriptorHandleForHeapStart());
  for (UINT n = 0; n < c_frameCount; n++) {
    DX::ThrowIfFailed(
        m_swapChain->GetBuffer(n, IID_PPV_ARGS(&m_renderTargets[n])));
    m_d3dDevice->CreateRenderTargetView(m_renderTargets[n].Get(), nullptr,
                                        rtvDescriptor);
    rtvDescriptor.Offset(m_rtvDescriptorSize);
    WCHAR name[25];
    if (swprintf_s(name, L"m_renderTargets[%u]", n) > 0) {
      DX::SetName(m_renderTargets[n].Get(), name);
    }
    ComPtr<ID3D11Resource> d3d11Resource;
    D3D11_RESOURCE_FLAGS d3d11Flags = {D3D11_BIND_RENDER_TARGET};
    DX::ThrowIfFailed(m_d3d11On12Device->CreateWrappedResource(
        m_renderTargets[n].Get(), &d3d11Flags,
        D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_PRESENT,
        IID_PPV_ARGS(&d3d11Resource)));
    ComPtr<IDXGISurface> dxgiSurface;
    DX::ThrowIfFailed(d3d11Resource.As(&dxgiSurface));
    D2D1_BITMAP_PROPERTIES1 bitmapProperties = D2D1::BitmapProperties1(
        D2D1_BITMAP_OPTIONS_TARGET | D2D1_BITMAP_OPTIONS_CANNOT_DRAW,
        D2D1::PixelFormat(m_backBufferFormat, D2D1_ALPHA_MODE_PREMULTIPLIED),
        m_dpi, m_dpi);
    DX::ThrowIfFailed(m_d2dContext->CreateBitmapFromDxgiSurface(
        dxgiSurface.Get(), &bitmapProperties, &m_d2dTargetBitmap[n]));
    m_d3d11RenderTargets[n] = d3d11Resource;
  }
  D3D12_HEAP_PROPERTIES depthHeapProperties =
      CD3DX12_HEAP_PROPERTIES(D3D12_HEAP_TYPE_DEFAULT);
  D3D12_RESOURCE_DESC depthResourceDesc = CD3DX12_RESOURCE_DESC::Tex2D(
      m_depthBufferFormat, backBufferWidth, backBufferHeight, 1, 1);
  depthResourceDesc.Flags |= D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL;
  CD3DX12_CLEAR_VALUE depthOptimizedClearValue(m_depthBufferFormat, 1.0f, 0);
  DX::ThrowIfFailed(m_d3dDevice->CreateCommittedResource(
      &depthHeapProperties, D3D12_HEAP_FLAG_NONE, &depthResourceDesc,
      D3D12_RESOURCE_STATE_DEPTH_WRITE, &depthOptimizedClearValue,
      IID_PPV_ARGS(&m_depthStencil)));
  NAME_D3D12_OBJECT(m_depthStencil);
  D3D12_DEPTH_STENCIL_VIEW_DESC dsvDesc = {};
  dsvDesc.Format = m_depthBufferFormat;
  dsvDesc.ViewDimension = D3D12_DSV_DIMENSION_TEXTURE2D;
  m_d3dDevice->CreateDepthStencilView(
      m_depthStencil.Get(), &dsvDesc,
      m_dsvHeap->GetCPUDescriptorHandleForHeapStart());
  m_screenViewport = {
      0.0f, 0.0f, m_d3dRenderTargetSize.Width, m_d3dRenderTargetSize.Height,
      0.0f, 1.0f};
}

void DX::DeviceResources::UpdateRenderTargetSize() {
  m_effectiveDpi = m_dpi;
  if (!DisplayMetrics::SupportHighResolutions &&
      m_dpi > DisplayMetrics::DpiThreshold) {
    float width = DX::ConvertDipsToPixels(m_logicalSize.Width, m_dpi);
    float height = DX::ConvertDipsToPixels(m_logicalSize.Height, m_dpi);
    if (max(width, height) > DisplayMetrics::WidthThreshold &&
        min(width, height) > DisplayMetrics::HeightThreshold) {
      m_effectiveDpi /= 2.0f;
    }
  }
  m_outputSize.Width =
      max(DX::ConvertDipsToPixels(m_logicalSize.Width, m_effectiveDpi), 1.0f);
  m_outputSize.Height =
      max(DX::ConvertDipsToPixels(m_logicalSize.Height, m_effectiveDpi), 1.0f);
}

void DX::DeviceResources::SetWindow(CoreWindow ^ window) {
  DisplayInformation ^ currentDisplayInformation =
      DisplayInformation::GetForCurrentView();
  m_window = window;
  m_logicalSize =
      Windows::Foundation::Size(window->Bounds.Width, window->Bounds.Height);
  m_nativeOrientation = currentDisplayInformation->NativeOrientation;
  m_currentOrientation = currentDisplayInformation->CurrentOrientation;
  m_dpi = currentDisplayInformation->LogicalDpi;
  CreateWindowSizeDependentResources();
}

void DX::DeviceResources::SetLogicalSize(
    Windows::Foundation::Size logicalSize) {
  if (m_logicalSize != logicalSize) {
    m_logicalSize = logicalSize;
    CreateWindowSizeDependentResources();
  }
}
void DX::DeviceResources::SetDpi(float dpi) {
  if (dpi != m_dpi) {
    m_dpi = dpi;
    m_logicalSize = Windows::Foundation::Size(m_window->Bounds.Width,
                                              m_window->Bounds.Height);
    CreateWindowSizeDependentResources();
  }
}
void DX::DeviceResources::SetCurrentOrientation(
    DisplayOrientations currentOrientation) {
  if (m_currentOrientation != currentOrientation) {
    m_currentOrientation = currentOrientation;
    CreateWindowSizeDependentResources();
  }
}

void DX::DeviceResources::ValidateDevice() {
  DXGI_ADAPTER_DESC previousDesc;
  {
    ComPtr<IDXGIAdapter1> previousDefaultAdapter;
    DX::ThrowIfFailed(m_dxgiFactory->EnumAdapters1(0, &previousDefaultAdapter));
    DX::ThrowIfFailed(previousDefaultAdapter->GetDesc(&previousDesc));
  }
  DXGI_ADAPTER_DESC currentDesc;
  {
    ComPtr<IDXGIFactory4> currentDxgiFactory;
    DX::ThrowIfFailed(CreateDXGIFactory1(IID_PPV_ARGS(&currentDxgiFactory)));
    ComPtr<IDXGIAdapter1> currentDefaultAdapter;
    DX::ThrowIfFailed(
        currentDxgiFactory->EnumAdapters1(0, &currentDefaultAdapter));
    DX::ThrowIfFailed(currentDefaultAdapter->GetDesc(&currentDesc));
  }
  if (previousDesc.AdapterLuid.LowPart != currentDesc.AdapterLuid.LowPart ||
      previousDesc.AdapterLuid.HighPart != currentDesc.AdapterLuid.HighPart ||
      FAILED(m_d3dDevice->GetDeviceRemovedReason())) {
    m_deviceRemoved = true;
  }
}

void DX::DeviceResources::Present() {
  HRESULT hr = m_swapChain->Present(1, 0);
  if (hr == DXGI_ERROR_DEVICE_REMOVED || hr == DXGI_ERROR_DEVICE_RESET) {
    m_deviceRemoved = true;
  } else {
    DX::ThrowIfFailed(hr);
    MoveToNextFrame();
  }
}

void DX::DeviceResources::WaitForGpu() {
  DX::ThrowIfFailed(
      m_commandQueue->Signal(m_fence.Get(), m_fenceValues[m_currentFrame]));
  DX::ThrowIfFailed(m_fence->SetEventOnCompletion(m_fenceValues[m_currentFrame],
                                                  m_fenceEvent));
  WaitForSingleObjectEx(m_fenceEvent, INFINITE, FALSE);
  m_fenceValues[m_currentFrame]++;
}

void DX::DeviceResources::MoveToNextFrame() {
  const UINT64 currentFenceValue = m_fenceValues[m_currentFrame];
  DX::ThrowIfFailed(m_commandQueue->Signal(m_fence.Get(), currentFenceValue));
  m_currentFrame = m_swapChain->GetCurrentBackBufferIndex();
  if (m_fence->GetCompletedValue() < m_fenceValues[m_currentFrame]) {
    DX::ThrowIfFailed(m_fence->SetEventOnCompletion(
        m_fenceValues[m_currentFrame], m_fenceEvent));
    WaitForSingleObjectEx(m_fenceEvent, INFINITE, FALSE);
  }
  m_fenceValues[m_currentFrame] = currentFenceValue + 1;
}

DXGI_MODE_ROTATION DX::DeviceResources::ComputeDisplayRotation() {
  DXGI_MODE_ROTATION rotation = DXGI_MODE_ROTATION_UNSPECIFIED;
  switch (m_nativeOrientation) {
  case DisplayOrientations::Landscape:
    switch (m_currentOrientation) {
    case DisplayOrientations::Landscape:
      rotation = DXGI_MODE_ROTATION_IDENTITY;
      break;
    case DisplayOrientations::Portrait:
      rotation = DXGI_MODE_ROTATION_ROTATE270;
      break;
    case DisplayOrientations::LandscapeFlipped:
      rotation = DXGI_MODE_ROTATION_ROTATE180;
      break;
    case DisplayOrientations::PortraitFlipped:
      rotation = DXGI_MODE_ROTATION_ROTATE90;
      break;
    }
    break;
  case DisplayOrientations::Portrait:
    switch (m_currentOrientation) {
    case DisplayOrientations::Landscape:
      rotation = DXGI_MODE_ROTATION_ROTATE90;
      break;
    case DisplayOrientations::Portrait:
      rotation = DXGI_MODE_ROTATION_IDENTITY;
      break;
    case DisplayOrientations::LandscapeFlipped:
      rotation = DXGI_MODE_ROTATION_ROTATE270;
      break;
    case DisplayOrientations::PortraitFlipped:
      rotation = DXGI_MODE_ROTATION_ROTATE180;
      break;
    }
    break;
  }
  return rotation;
}

void DX::DeviceResources::GetHardwareAdapter(IDXGIAdapter1 **ppAdapter) {
  ComPtr<IDXGIAdapter1> adapter;
  *ppAdapter = nullptr;
  for (UINT adapterIndex = 0;
       DXGI_ERROR_NOT_FOUND !=
       m_dxgiFactory->EnumAdapters1(adapterIndex, &adapter);
       adapterIndex++) {
    DXGI_ADAPTER_DESC1 desc;
    adapter->GetDesc1(&desc);
    if (desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) {
      continue;
    }
    if (SUCCEEDED(D3D12CreateDevice(adapter.Get(), D3D_FEATURE_LEVEL_11_0,
                                    __uuidof(ID3D12Device), nullptr))) {
      break;
    }
  }
  *ppAdapter = adapter.Detach();
}
