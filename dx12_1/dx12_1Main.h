#pragma once

#include "Common\DeviceResources.h"
#include "Common\StepTimer.h"
#include "Content\Sample3DSceneRenderer.h"
#include "Content\SampleFpsTextRenderer.h"
#include <memory>

// Representa contenido Direct3D en la pantalla.
namespace dx12_1 {
class dx12_1Main {
public:
  dx12_1Main();
  void
  CreateRenderers(const std::shared_ptr<DX::DeviceResources> &deviceResources);
  void Update();
  bool Render();

  void OnWindowSizeChanged();
  void OnSuspending();
  void OnResuming();
  void OnDeviceRemoved();

private:
  // TODO: Sustituir con sus propios representadores de contenido.
  std::unique_ptr<Sample3DSceneRenderer> m_sceneRenderer;
  std::unique_ptr<SampleFpsTextRenderer> m_fpsTextRenderer;

  // Temporizador de bucle de representación.
  DX::StepTimer m_timer;
};
} // namespace dx12_1