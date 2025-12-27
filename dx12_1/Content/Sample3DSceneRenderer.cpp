// MUST BE LINE 1: Precompiled Header
#include "pch.h"

#include "..\Common\DirectXHelper.h"
#include "Sample3DSceneRenderer.h"
#include <ppltasks.h>
#include <synchapi.h>


using namespace Concurrency;
using namespace DirectX;
using namespace Microsoft::WRL;
using namespace Windows::Foundation;
using namespace Windows::Storage;

namespace dx12_1 {
Platform::String ^ AngleKey = "Angle";
Platform::String ^ TrackingKey = "Tracking";

Sample3DSceneRenderer::Sample3DSceneRenderer(
    const std::shared_ptr<DX::DeviceResources> &deviceResources)
    : m_loadingComplete(false), m_radiansPerSecond(XM_PIDIV4), m_angle(0),
      m_tracking(false), m_mappedConstantBuffer(nullptr),
      m_deviceResources(deviceResources) {
  LoadState();
  ZeroMemory(&m_constantBufferData, sizeof(m_constantBufferData));
  CreateDeviceDependentResources();
  CreateWindowSizeDependentResources();
}

Sample3DSceneRenderer::~Sample3DSceneRenderer() {
  if (m_constantBuffer) {
    m_constantBuffer->Unmap(0, nullptr);
  }
  m_mappedConstantBuffer = nullptr;
}

void Sample3DSceneRenderer::CreateDeviceDependentResources() {
  auto d3dDevice = m_deviceResources->GetD3DDevice();
  {
    CD3DX12_DESCRIPTOR_RANGE range;
    CD3DX12_ROOT_PARAMETER parameter;
    range.Init(D3D12_DESCRIPTOR_RANGE_TYPE_CBV, 1, 0);
    parameter.InitAsDescriptorTable(1, &range, D3D12_SHADER_VISIBILITY_VERTEX);
    CD3DX12_ROOT_SIGNATURE_DESC descRootSignature;
    descRootSignature.Init(
        1, &parameter, 0, nullptr,
        D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT |
            D3D12_ROOT_SIGNATURE_FLAG_DENY_DOMAIN_SHADER_ROOT_ACCESS |
            D3D12_ROOT_SIGNATURE_FLAG_DENY_GEOMETRY_SHADER_ROOT_ACCESS |
            D3D12_ROOT_SIGNATURE_FLAG_DENY_HULL_SHADER_ROOT_ACCESS |
            D3D12_ROOT_SIGNATURE_FLAG_DENY_PIXEL_SHADER_ROOT_ACCESS);
    ComPtr<ID3DBlob> pSignature, pError;
    DX::ThrowIfFailed(D3D12SerializeRootSignature(&descRootSignature,
                                                  D3D_ROOT_SIGNATURE_VERSION_1,
                                                  &pSignature, &pError));
    DX::ThrowIfFailed(d3dDevice->CreateRootSignature(
        0, pSignature->GetBufferPointer(), pSignature->GetBufferSize(),
        IID_PPV_ARGS(&m_rootSignature)));
    NAME_D3D12_OBJECT(m_rootSignature);
  }
  auto createVSTask = DX::ReadDataAsync(L"SampleVertexShader.cso")
                          .then([this](std::vector<byte> &fileData) {
                            m_vertexShader = fileData;
                          });
  auto createPSTask = DX::ReadDataAsync(L"SamplePixelShader.cso")
                          .then([this](std::vector<byte> &fileData) {
                            m_pixelShader = fileData;
                          });
  auto createPipelineStateTask = (createPSTask && createVSTask).then([this]() {
    static const D3D12_INPUT_ELEMENT_DESC inputLayout[] = {
        {"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0,
         D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
        {"COLOR", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 12,
         D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
    };
    D3D12_GRAPHICS_PIPELINE_STATE_DESC state = {};
    state.InputLayout = {inputLayout, _countof(inputLayout)};
    state.pRootSignature = m_rootSignature.Get();
    state.VS =
        CD3DX12_SHADER_BYTECODE(&m_vertexShader[0], m_vertexShader.size());
    state.PS = CD3DX12_SHADER_BYTECODE(&m_pixelShader[0], m_pixelShader.size());
    state.RasterizerState = CD3DX12_RASTERIZER_DESC(D3D12_DEFAULT);
    state.BlendState = CD3DX12_BLEND_DESC(D3D12_DEFAULT);
    state.DepthStencilState = CD3DX12_DEPTH_STENCIL_DESC(D3D12_DEFAULT);
    state.SampleMask = UINT_MAX;
    state.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
    state.NumRenderTargets = 1;
    state.RTVFormats[0] = m_deviceResources->GetBackBufferFormat();
    state.DSVFormat = m_deviceResources->GetDepthBufferFormat();
    state.SampleDesc.Count = 1;
    DX::ThrowIfFailed(
        m_deviceResources->GetD3DDevice()->CreateGraphicsPipelineState(
            &state, IID_PPV_ARGS(&m_pipelineState)));
    m_vertexShader.clear();
    m_pixelShader.clear();
  });
  auto createAssetsTask = createPipelineStateTask.then([this]() {
    auto d3dDevice = m_deviceResources->GetD3DDevice();
    DX::ThrowIfFailed(d3dDevice->CreateCommandList(
        0, D3D12_COMMAND_LIST_TYPE_DIRECT,
        m_deviceResources->GetCommandAllocator(), m_pipelineState.Get(),
        IID_PPV_ARGS(&m_commandList)));
    VertexPositionColor cubeVertices[] = {
        {XMFLOAT3(-0.5f, -0.5f, -0.5f), XMFLOAT3(0.0f, 0.0f, 0.0f)},
        {XMFLOAT3(-0.5f, -0.5f, 0.5f), XMFLOAT3(0.0f, 0.0f, 1.0f)},
        {XMFLOAT3(-0.5f, 0.5f, -0.5f), XMFLOAT3(0.0f, 1.0f, 0.0f)},
        {XMFLOAT3(-0.5f, 0.5f, 0.5f), XMFLOAT3(0.0f, 1.0f, 1.0f)},
        {XMFLOAT3(0.5f, -0.5f, -0.5f), XMFLOAT3(1.0f, 0.0f, 0.0f)},
        {XMFLOAT3(0.5f, -0.5f, 0.5f), XMFLOAT3(1.0f, 0.0f, 1.0f)},
        {XMFLOAT3(0.5f, 0.5f, -0.5f), XMFLOAT3(1.0f, 1.0f, 0.0f)},
        {XMFLOAT3(0.5f, 0.5f, 0.5f), XMFLOAT3(1.0f, 1.0f, 1.0f)},
    };
    const UINT vertexBufferSize = sizeof(cubeVertices);
    CD3DX12_HEAP_PROPERTIES defaultHeapProperties(D3D12_HEAP_TYPE_DEFAULT);
    CD3DX12_RESOURCE_DESC vertexBufferDesc =
        CD3DX12_RESOURCE_DESC::Buffer(vertexBufferSize);
    DX::ThrowIfFailed(d3dDevice->CreateCommittedResource(
        &defaultHeapProperties, D3D12_HEAP_FLAG_NONE, &vertexBufferDesc,
        D3D12_RESOURCE_STATE_COPY_DEST, nullptr,
        IID_PPV_ARGS(&m_vertexBuffer)));
    CD3DX12_HEAP_PROPERTIES uploadHeapProperties(D3D12_HEAP_TYPE_UPLOAD);
    ComPtr<ID3D12Resource> vertexBufferUpload;
    DX::ThrowIfFailed(d3dDevice->CreateCommittedResource(
        &uploadHeapProperties, D3D12_HEAP_FLAG_NONE, &vertexBufferDesc,
        D3D12_RESOURCE_STATE_GENERIC_READ, nullptr,
        IID_PPV_ARGS(&vertexBufferUpload)));
    D3D12_SUBRESOURCE_DATA vertexData = {cubeVertices, vertexBufferSize,
                                         vertexBufferSize};
    UpdateSubresources(m_commandList.Get(), m_vertexBuffer.Get(),
                       vertexBufferUpload.Get(), 0, 0, 1, &vertexData);
    CD3DX12_RESOURCE_BARRIER vBarrier = CD3DX12_RESOURCE_BARRIER::Transition(
        m_vertexBuffer.Get(), D3D12_RESOURCE_STATE_COPY_DEST,
        D3D12_RESOURCE_STATE_VERTEX_AND_CONSTANT_BUFFER);
    m_commandList->ResourceBarrier(1, &vBarrier);

    unsigned short cubeIndices[] = {0, 2, 1, 1, 2, 3, 4, 5, 6, 5, 7, 6,
                                    0, 1, 5, 0, 5, 4, 2, 6, 7, 2, 7, 3,
                                    0, 4, 6, 0, 6, 2, 1, 3, 7, 1, 7, 5};
    const UINT indexBufferSize = sizeof(cubeIndices);
    CD3DX12_RESOURCE_DESC indexBufferDesc =
        CD3DX12_RESOURCE_DESC::Buffer(indexBufferSize);
    DX::ThrowIfFailed(d3dDevice->CreateCommittedResource(
        &defaultHeapProperties, D3D12_HEAP_FLAG_NONE, &indexBufferDesc,
        D3D12_RESOURCE_STATE_COPY_DEST, nullptr, IID_PPV_ARGS(&m_indexBuffer)));
    ComPtr<ID3D12Resource> indexBufferUpload;
    DX::ThrowIfFailed(d3dDevice->CreateCommittedResource(
        &uploadHeapProperties, D3D12_HEAP_FLAG_NONE, &indexBufferDesc,
        D3D12_RESOURCE_STATE_GENERIC_READ, nullptr,
        IID_PPV_ARGS(&indexBufferUpload)));
    D3D12_SUBRESOURCE_DATA indexData = {cubeIndices, indexBufferSize,
                                        indexBufferSize};
    UpdateSubresources(m_commandList.Get(), m_indexBuffer.Get(),
                       indexBufferUpload.Get(), 0, 0, 1, &indexData);
    CD3DX12_RESOURCE_BARRIER iBarrier = CD3DX12_RESOURCE_BARRIER::Transition(
        m_indexBuffer.Get(), D3D12_RESOURCE_STATE_COPY_DEST,
        D3D12_RESOURCE_STATE_INDEX_BUFFER);
    m_commandList->ResourceBarrier(1, &iBarrier);

    D3D12_DESCRIPTOR_HEAP_DESC heapDesc = {
        D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV, DX::c_frameCount * 3,
        D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE};
    DX::ThrowIfFailed(
        d3dDevice->CreateDescriptorHeap(&heapDesc, IID_PPV_ARGS(&m_cbvHeap)));
    m_cbvDescriptorSize = d3dDevice->GetDescriptorHandleIncrementSize(
        D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
    CD3DX12_RESOURCE_DESC cbDesc = CD3DX12_RESOURCE_DESC::Buffer(
        DX::c_frameCount * 3 * c_alignedConstantBufferSize);
    DX::ThrowIfFailed(d3dDevice->CreateCommittedResource(
        &uploadHeapProperties, D3D12_HEAP_FLAG_NONE, &cbDesc,
        D3D12_RESOURCE_STATE_GENERIC_READ, nullptr,
        IID_PPV_ARGS(&m_constantBuffer)));
    D3D12_GPU_VIRTUAL_ADDRESS cbGpuAddress =
        m_constantBuffer->GetGPUVirtualAddress();
    CD3DX12_CPU_DESCRIPTOR_HANDLE cbCpuHandle(
        m_cbvHeap->GetCPUDescriptorHandleForHeapStart());
    for (int n = 0; n < (int)DX::c_frameCount * 3; n++) {
      D3D12_CONSTANT_BUFFER_VIEW_DESC desc = {cbGpuAddress,
                                              c_alignedConstantBufferSize};
      d3dDevice->CreateConstantBufferView(&desc, cbCpuHandle);
      cbGpuAddress += desc.SizeInBytes;
      cbCpuHandle.Offset(m_cbvDescriptorSize);
    }
    CD3DX12_RANGE readRange(0, 0);
    DX::ThrowIfFailed(m_constantBuffer->Map(
        0, &readRange, reinterpret_cast<void **>(&m_mappedConstantBuffer)));
    ZeroMemory(m_mappedConstantBuffer,
               DX::c_frameCount * 3 * c_alignedConstantBufferSize);

    std::vector<VertexPositionColor> sVerts;
    std::vector<unsigned short> sInds;
    const UINT slices = 20, stacks = 20;
    const float rad = 0.5f;
    for (UINT i = 0; i <= stacks; ++i) {
      float phi = XM_PI * (float)i / stacks;
      for (UINT j = 0; j <= slices; ++j) {
        float theta = XM_2PI * (float)j / slices;
        VertexPositionColor v;
        v.pos = {rad * sinf(phi) * cosf(theta), rad * cosf(phi),
                 rad * sinf(phi) * sinf(theta)};
        v.color = {0, 1, 0};
        sVerts.push_back(v);
      }
    }
    for (UINT i = 0; i < stacks; ++i) {
      for (UINT j = 0; j < slices; ++j) {
        sInds.push_back(i * (slices + 1) + j);
        sInds.push_back((i + 1) * (slices + 1) + j);
        sInds.push_back((i + 1) * (slices + 1) + (j + 1));
        sInds.push_back(i * (slices + 1) + j);
        sInds.push_back((i + 1) * (slices + 1) + (j + 1));
        sInds.push_back(i * (slices + 1) + (j + 1));
      }
    }
    m_sphereIndexCount = (UINT)sInds.size();
    const UINT vSize = (UINT)(sVerts.size() * sizeof(VertexPositionColor));
    CD3DX12_RESOURCE_DESC vBDesc = CD3DX12_RESOURCE_DESC::Buffer(vSize);
    DX::ThrowIfFailed(d3dDevice->CreateCommittedResource(
        &defaultHeapProperties, D3D12_HEAP_FLAG_NONE, &vBDesc,
        D3D12_RESOURCE_STATE_COPY_DEST, nullptr,
        IID_PPV_ARGS(&m_sphereVertexBuffer)));
    ComPtr<ID3D12Resource> vBUpload;
    DX::ThrowIfFailed(d3dDevice->CreateCommittedResource(
        &uploadHeapProperties, D3D12_HEAP_FLAG_NONE, &vBDesc,
        D3D12_RESOURCE_STATE_GENERIC_READ, nullptr, IID_PPV_ARGS(&vBUpload)));
    D3D12_SUBRESOURCE_DATA vSB = {sVerts.data(), vSize, vSize};
    UpdateSubresources(m_commandList.Get(), m_sphereVertexBuffer.Get(),
                       vBUpload.Get(), 0, 0, 1, &vSB);
    CD3DX12_RESOURCE_BARRIER vB = CD3DX12_RESOURCE_BARRIER::Transition(
        m_sphereVertexBuffer.Get(), D3D12_RESOURCE_STATE_COPY_DEST,
        D3D12_RESOURCE_STATE_VERTEX_AND_CONSTANT_BUFFER);
    m_commandList->ResourceBarrier(1, &vB);
    const UINT iSize = (UINT)(sInds.size() * sizeof(unsigned short));
    CD3DX12_RESOURCE_DESC iBDesc = CD3DX12_RESOURCE_DESC::Buffer(iSize);
    DX::ThrowIfFailed(d3dDevice->CreateCommittedResource(
        &defaultHeapProperties, D3D12_HEAP_FLAG_NONE, &iBDesc,
        D3D12_RESOURCE_STATE_COPY_DEST, nullptr,
        IID_PPV_ARGS(&m_sphereIndexBuffer)));
    ComPtr<ID3D12Resource> iBUpload;
    DX::ThrowIfFailed(d3dDevice->CreateCommittedResource(
        &uploadHeapProperties, D3D12_HEAP_FLAG_NONE, &iBDesc,
        D3D12_RESOURCE_STATE_GENERIC_READ, nullptr, IID_PPV_ARGS(&iBUpload)));
    D3D12_SUBRESOURCE_DATA iSB = {sInds.data(), iSize, iSize};
    UpdateSubresources(m_commandList.Get(), m_sphereIndexBuffer.Get(),
                       iBUpload.Get(), 0, 0, 1, &iSB);
    CD3DX12_RESOURCE_BARRIER iB = CD3DX12_RESOURCE_BARRIER::Transition(
        m_sphereIndexBuffer.Get(), D3D12_RESOURCE_STATE_COPY_DEST,
        D3D12_RESOURCE_STATE_INDEX_BUFFER);
    m_commandList->ResourceBarrier(1, &iB);
    m_sphereVertexBufferView = {m_sphereVertexBuffer->GetGPUVirtualAddress(),
                                vSize, sizeof(VertexPositionColor)};
    m_sphereIndexBufferView = {m_sphereIndexBuffer->GetGPUVirtualAddress(),
                               iSize, DXGI_FORMAT_R16_UINT};

    DX::ThrowIfFailed(m_commandList->Close());
    ID3D12CommandList *lists[] = {m_commandList.Get()};
    m_deviceResources->GetCommandQueue()->ExecuteCommandLists(1, lists);
    m_vertexBufferView = {m_vertexBuffer->GetGPUVirtualAddress(),
                          vertexBufferSize, sizeof(VertexPositionColor)};
    m_indexBufferView = {m_indexBuffer->GetGPUVirtualAddress(), indexBufferSize,
                         DXGI_FORMAT_R16_UINT};
    m_deviceResources->WaitForGpu();
  });
  createAssetsTask.then([this]() { m_loadingComplete = true; });
}

void Sample3DSceneRenderer::CreateWindowSizeDependentResources() {
  Size out = m_deviceResources->GetOutputSize();
  float aspect = out.Width / out.Height;
  float fov = 70.0f * XM_PI / 180.0f;
  D3D12_VIEWPORT vp = m_deviceResources->GetScreenViewport();
  m_scissorRect = {0, 0, (LONG)vp.Width, (LONG)vp.Height};
  if (aspect < 1.0f)
    fov *= 2.0f;
  XMMATRIX proj = XMMatrixPerspectiveFovRH(fov, aspect, 0.01f, 100.0f);
  XMFLOAT4X4 orient = m_deviceResources->GetOrientationTransform3D();
  XMStoreFloat4x4(&m_constantBufferData.projection,
                  XMMatrixTranspose(proj * XMLoadFloat4x4(&orient)));
  static const XMVECTORF32 eye = {0, 1.5f, 5, 0}, at = {0, 0, 0, 0},
                           up = {0, 1, 0, 0};
  XMStoreFloat4x4(&m_constantBufferData.view,
                  XMMatrixTranspose(XMMatrixLookAtRH(eye, at, up)));
}

void Sample3DSceneRenderer::Update(DX::StepTimer const &timer) {
  if (m_loadingComplete) {
    if (!m_tracking) {
      m_angle += (float)timer.GetElapsedSeconds() * m_radiansPerSecond;
      Rotate(m_angle);
    }
    int frameIndex = m_deviceResources->GetCurrentFrameIndex();
    XMMATRIX m1 = XMMatrixTranslation(-1.5f, 0, 0) * XMMatrixRotationY(m_angle);
    XMStoreFloat4x4(&m_constantBufferData.model, XMMatrixTranspose(m1));
    memcpy(m_mappedConstantBuffer +
               (frameIndex * 3 + 0) * c_alignedConstantBufferSize,
           &m_constantBufferData, sizeof(m_constantBufferData));
    XMMATRIX m2 = XMMatrixRotationY(m_angle * 0.5f);
    XMStoreFloat4x4(&m_constantBufferData.model, XMMatrixTranspose(m2));
    memcpy(m_mappedConstantBuffer +
               (frameIndex * 3 + 1) * c_alignedConstantBufferSize,
           &m_constantBufferData, sizeof(m_constantBufferData));
    XMMATRIX m3 = XMMatrixScaling(0.5f, 0.5f, 0.5f) *
                  XMMatrixTranslation(1.5f, 0, 0) * XMMatrixRotationY(-m_angle);
    XMStoreFloat4x4(&m_constantBufferData.model, XMMatrixTranspose(m3));
    memcpy(m_mappedConstantBuffer +
               (frameIndex * 3 + 2) * c_alignedConstantBufferSize,
           &m_constantBufferData, sizeof(m_constantBufferData));
  }
}

void Sample3DSceneRenderer::SaveState() {
  auto v = ApplicationData::Current->LocalSettings->Values;
  if (v->HasKey(AngleKey))
    v->Remove(AngleKey);
  if (v->HasKey(TrackingKey))
    v->Remove(TrackingKey);
  v->Insert(AngleKey, PropertyValue::CreateSingle(m_angle));
  v->Insert(TrackingKey, PropertyValue::CreateBoolean(m_tracking));
}
void Sample3DSceneRenderer::LoadState() {
  auto v = ApplicationData::Current->LocalSettings->Values;
  if (v->HasKey(AngleKey)) {
    m_angle = safe_cast<IPropertyValue ^>(v->Lookup(AngleKey))->GetSingle();
    v->Remove(AngleKey);
  }
  if (v->HasKey(TrackingKey)) {
    m_tracking =
        safe_cast<IPropertyValue ^>(v->Lookup(TrackingKey))->GetBoolean();
    v->Remove(TrackingKey);
  }
}
void Sample3DSceneRenderer::Rotate(float rad) {
  XMStoreFloat4x4(&m_constantBufferData.model,
                  XMMatrixTranspose(XMMatrixRotationY(rad)));
}
void Sample3DSceneRenderer::StartTracking() { m_tracking = true; }
void Sample3DSceneRenderer::TrackingUpdate(float x) {
  if (m_tracking)
    Rotate(XM_2PI * 2.0f * x / m_deviceResources->GetOutputSize().Width);
}
void Sample3DSceneRenderer::StopTracking() { m_tracking = false; }

bool Sample3DSceneRenderer::Render() {
  if (!m_loadingComplete)
    return false;
  m_deviceResources->GetCommandAllocator()->Reset();
  m_commandList->Reset(m_deviceResources->GetCommandAllocator(),
                       m_pipelineState.Get());
  m_commandList->SetGraphicsRootSignature(m_rootSignature.Get());
  ID3D12DescriptorHeap *heaps[] = {m_cbvHeap.Get()};
  m_commandList->SetDescriptorHeaps(1, heaps);
  D3D12_VIEWPORT vp = m_deviceResources->GetScreenViewport();
  m_commandList->RSSetViewports(1, &vp);
  m_commandList->RSSetScissorRects(1, &m_scissorRect);
  CD3DX12_RESOURCE_BARRIER b1 = CD3DX12_RESOURCE_BARRIER::Transition(
      m_deviceResources->GetRenderTarget(), D3D12_RESOURCE_STATE_PRESENT,
      D3D12_RESOURCE_STATE_RENDER_TARGET);
  m_commandList->ResourceBarrier(1, &b1);
  D3D12_CPU_DESCRIPTOR_HANDLE rtv = m_deviceResources->GetRenderTargetView(),
                              dsv = m_deviceResources->GetDepthStencilView();
  m_commandList->ClearRenderTargetView(rtv, DirectX::Colors::CornflowerBlue, 0,
                                       nullptr);
  m_commandList->ClearDepthStencilView(dsv, D3D12_CLEAR_FLAG_DEPTH, 1.0f, 0, 0,
                                       nullptr);
  m_commandList->OMSetRenderTargets(1, &rtv, false, &dsv);
  m_commandList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
  int fIdx = m_deviceResources->GetCurrentFrameIndex();
  auto draw = [&](int i, D3D12_VERTEX_BUFFER_VIEW *v,
                  D3D12_INDEX_BUFFER_VIEW *idx, UINT count) {
    m_commandList->SetGraphicsRootDescriptorTable(
        0, CD3DX12_GPU_DESCRIPTOR_HANDLE(
               m_cbvHeap->GetGPUDescriptorHandleForHeapStart(), fIdx * 3 + i,
               m_cbvDescriptorSize));
    m_commandList->IASetVertexBuffers(0, 1, v);
    m_commandList->IASetIndexBuffer(idx);
    m_commandList->DrawIndexedInstanced(count, 1, 0, 0, 0);
  };
  draw(0, &m_vertexBufferView, &m_indexBufferView, 36);
  draw(1, &m_sphereVertexBufferView, &m_sphereIndexBufferView,
       m_sphereIndexCount);
  draw(2, &m_vertexBufferView, &m_indexBufferView, 36);
  CD3DX12_RESOURCE_BARRIER b2 = CD3DX12_RESOURCE_BARRIER::Transition(
      m_deviceResources->GetRenderTarget(), D3D12_RESOURCE_STATE_RENDER_TARGET,
      D3D12_RESOURCE_STATE_PRESENT);
  m_commandList->ResourceBarrier(1, &b2);
  DX::ThrowIfFailed(m_commandList->Close());
  ID3D12CommandList *list[] = {m_commandList.Get()};
  m_deviceResources->GetCommandQueue()->ExecuteCommandLists(1, list);
  return true;
}
} // namespace dx12_1
