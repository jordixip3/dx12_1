// MUST BE LINE 1: Precompiled Header
#include "pch.h"

#include "Common\DirectXHelper.h"
#include "dx12_1Main.h"


using namespace dx12_1;
using namespace Windows::Foundation;
using namespace Windows::System::Threading;
using namespace Concurrency;

dx12_1Main::dx12_1Main() {}

void dx12_1Main::CreateRenderers(
    const std::shared_ptr<DX::DeviceResources> &deviceResources) {
  m_sceneRenderer = std::unique_ptr<Sample3DSceneRenderer>(
      new Sample3DSceneRenderer(deviceResources));
  m_fpsTextRenderer = std::unique_ptr<SampleFpsTextRenderer>(
      new SampleFpsTextRenderer(deviceResources));
  OnWindowSizeChanged();
}

void dx12_1Main::Update() {
  m_timer.Tick([&]() {
    m_sceneRenderer->Update(m_timer);
    m_fpsTextRenderer->Update(L"Rendering 3 Objects");
  });
}

bool dx12_1Main::Render() {
  if (m_timer.GetFrameCount() == 0)
    return false;
  m_sceneRenderer->Render();
  m_fpsTextRenderer->Render();
  return true;
}

void dx12_1Main::OnWindowSizeChanged() {
  m_sceneRenderer->CreateWindowSizeDependentResources();
}

void dx12_1Main::OnSuspending() { m_sceneRenderer->SaveState(); }
void dx12_1Main::OnResuming() {}
void dx12_1Main::OnDeviceRemoved() {
  m_sceneRenderer->SaveState();
  m_sceneRenderer = nullptr;
  m_fpsTextRenderer = nullptr;
}
