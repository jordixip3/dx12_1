#pragma once

#include "d3dx12.h"
#include <DirectXMath.h>
#include <agile.h>
#include <d2d1_2.h>
#include <d2d1_3.h>
#include <d2d1effects_2.h>
#include <d3d11_3.h>
#include <d3d11on12.h>
#include <d3d12.h>
#include <dwrite_3.h>
#include <dxgi1_4.h>
#include <wrl.h>
#include <wrl/client.h>

namespace DX {
static const UINT c_frameCount = 3; // Use el almacenamiento en búfer triple.

// Controla todos los recursos de dispositivo de DirectX.
class DeviceResources {
public:
  DeviceResources(DXGI_FORMAT backBufferFormat = DXGI_FORMAT_B8G8R8A8_UNORM,
                  DXGI_FORMAT depthBufferFormat = DXGI_FORMAT_D32_FLOAT);
  void SetWindow(Windows::UI::Core::CoreWindow ^ window);
  void SetLogicalSize(Windows::Foundation::Size logicalSize);
  void SetCurrentOrientation(
      Windows::Graphics::Display::DisplayOrientations currentOrientation);
  void SetDpi(float dpi);
  void ValidateDevice();
  void Present();
  void WaitForGpu();

  // Tamaño del destino de representación en píxeles.
  Windows::Foundation::Size GetOutputSize() const { return m_outputSize; }

  // Tamaño del destino de representación en puntos por pulgada.
  Windows::Foundation::Size GetLogicalSize() const { return m_logicalSize; }

  float GetDpi() const { return m_effectiveDpi; }
  bool IsDeviceRemoved() const { return m_deviceRemoved; }

  // Descriptores de acceso D3D.
  ID3D12Device *GetD3DDevice() const { return m_d3dDevice.Get(); }
  IDXGISwapChain3 *GetSwapChain() const { return m_swapChain.Get(); }
  ID3D12Resource *GetRenderTarget() const {
    return m_renderTargets[m_currentFrame].Get();
  }
  ID3D12Resource *GetDepthStencil() const { return m_depthStencil.Get(); }
  ID3D12CommandQueue *GetCommandQueue() const { return m_commandQueue.Get(); }
  ID3D12CommandAllocator *GetCommandAllocator() const {
    return m_commandAllocators[m_currentFrame].Get();
  }
  DXGI_FORMAT GetBackBufferFormat() const { return m_backBufferFormat; }
  DXGI_FORMAT GetDepthBufferFormat() const { return m_depthBufferFormat; }
  D3D12_VIEWPORT GetScreenViewport() const { return m_screenViewport; }
  DirectX::XMFLOAT4X4 GetOrientationTransform3D() const {
    return m_orientationTransform3D;
  }
  UINT GetCurrentFrameIndex() const { return m_currentFrame; }

  CD3DX12_CPU_DESCRIPTOR_HANDLE GetRenderTargetView() const {
    return CD3DX12_CPU_DESCRIPTOR_HANDLE(
        m_rtvHeap->GetCPUDescriptorHandleForHeapStart(), m_currentFrame,
        m_rtvDescriptorSize);
  }
  CD3DX12_CPU_DESCRIPTOR_HANDLE GetDepthStencilView() const {
    return CD3DX12_CPU_DESCRIPTOR_HANDLE(
        m_dsvHeap->GetCPUDescriptorHandleForHeapStart());
  }

  // D2D Accessors.
  ID2D1Device2 *GetD2DDevice() const { return m_d2dDevice.Get(); }
  ID2D1DeviceContext2 *GetD2DDeviceContext() const {
    return m_d2dContext.Get();
  }
  ID2D1Factory3 *GetD2DFactory() const { return m_d2dFactory.Get(); }
  ID2D1Bitmap1 *GetD2DTargetBitmap() const {
    return m_d2dTargetBitmap[m_currentFrame].Get();
  }
  IDWriteFactory3 *GetDWriteFactory() const { return m_dwriteFactory.Get(); }
  D2D1::Matrix3x2F GetOrientationTransform2D() const {
    return m_orientationTransform2D;
  }
  ID3D11On12Device *GetD3D11On12Device() const {
    return m_d3d11On12Device.Get();
  }
  ID3D11Resource *GetD3D11RenderTarget() const {
    return m_d3d11RenderTargets[m_currentFrame].Get();
  }
  ID3D11DeviceContext *GetD3D11DeviceContext() const {
    return m_d3d11DeviceContext.Get();
  }

private:
  void CreateDeviceIndependentResources();
  void CreateDeviceResources();
  void CreateWindowSizeDependentResources();
  void UpdateRenderTargetSize();
  void MoveToNextFrame();
  DXGI_MODE_ROTATION ComputeDisplayRotation();
  void GetHardwareAdapter(IDXGIAdapter1 **ppAdapter);

  UINT m_currentFrame;

  // Objetos de Direct3D.
  Microsoft::WRL::ComPtr<ID3D12Device> m_d3dDevice;
  Microsoft::WRL::ComPtr<IDXGIFactory4> m_dxgiFactory;
  Microsoft::WRL::ComPtr<IDXGISwapChain3> m_swapChain;
  Microsoft::WRL::ComPtr<ID3D12Resource> m_renderTargets[c_frameCount];
  Microsoft::WRL::ComPtr<ID3D12Resource> m_depthStencil;
  Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> m_rtvHeap;
  Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> m_dsvHeap;
  Microsoft::WRL::ComPtr<ID3D12CommandQueue> m_commandQueue;
  Microsoft::WRL::ComPtr<ID3D12CommandAllocator>
      m_commandAllocators[c_frameCount];
  DXGI_FORMAT m_backBufferFormat;
  DXGI_FORMAT m_depthBufferFormat;
  D3D12_VIEWPORT m_screenViewport;
  UINT m_rtvDescriptorSize;
  bool m_deviceRemoved;

  // Sincronización de la CPU/GPU.
  Microsoft::WRL::ComPtr<ID3D12Fence> m_fence;
  UINT64 m_fenceValues[c_frameCount];
  HANDLE m_fenceEvent;

  // Referencia almacenada en caché a la ventana.
  Platform::Agile<Windows::UI::Core::CoreWindow> m_window;

  // Propiedades del dispositivo almacenado en caché.
  Windows::Foundation::Size m_d3dRenderTargetSize;
  Windows::Foundation::Size m_outputSize;
  Windows::Foundation::Size m_logicalSize;
  Windows::Graphics::Display::DisplayOrientations m_nativeOrientation;
  Windows::Graphics::Display::DisplayOrientations m_currentOrientation;
  float m_dpi;

  // Este es el valor de PPP que se notificará a la aplicación. Tiene en cuenta
  // si la aplicación admite pantallas de alta resolución o no.
  float m_effectiveDpi;

  // Transformaciones usadas para la orientación de pantalla.
  DirectX::XMFLOAT4X4 m_orientationTransform3D;
  D2D1::Matrix3x2F m_orientationTransform2D;

  // Recursos de Direct2D.
  Microsoft::WRL::ComPtr<ID2D1Factory3> m_d2dFactory;
  Microsoft::WRL::ComPtr<ID2D1Device2> m_d2dDevice;
  Microsoft::WRL::ComPtr<ID2D1DeviceContext2> m_d2dContext;
  Microsoft::WRL::ComPtr<ID2D1Bitmap1> m_d2dTargetBitmap[c_frameCount];

  // Recursos de DirectWrite.
  Microsoft::WRL::ComPtr<IDWriteFactory3> m_dwriteFactory;

  // Recursos de interbloqueo de Direct3D 11.
  Microsoft::WRL::ComPtr<ID3D11DeviceContext> m_d3d11DeviceContext;
  Microsoft::WRL::ComPtr<ID3D11On12Device> m_d3d11On12Device;
  Microsoft::WRL::ComPtr<ID3D11Resource> m_d3d11RenderTargets[c_frameCount];
};
} // namespace DX
