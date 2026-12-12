/*
 * SPDX-FileCopyrightText: (C) 2026 Seamline contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "server/AudioPlayback.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <audioclient.h>
#include <mmdeviceapi.h>
#include <wrl/client.h>

#include <initguid.h>

#include <functiondiscoverykeys_devpkey.h>

namespace deskflow::audio {
namespace {
using Microsoft::WRL::ComPtr;

bool matches(IPropertyStore *properties, const PROPERTYKEY &key, const wchar_t *expected)
{
  PROPVARIANT value{};
  const bool match = SUCCEEDED(properties->GetValue(key, &value)) && value.vt == VT_LPWSTR && value.pwszVal &&
                     wcscmp(value.pwszVal, expected) == 0;
  PropVariantClear(&value);
  return match;
}

// Activate the exact virtual endpoint. A default-device mapper could send
// private speech to speakers on unplug or when Windows reorders devices.
ComPtr<IMMDevice> cableInput()
{
  ComPtr<IMMDeviceEnumerator> enumerator;
  ComPtr<IMMDeviceCollection> devices;
  UINT count = 0;
  if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, IID_PPV_ARGS(&enumerator))) ||
      FAILED(enumerator->EnumAudioEndpoints(eRender, DEVICE_STATE_ACTIVE, &devices)) ||
      FAILED(devices->GetCount(&count)))
    return {};
  for (UINT i = 0; i < count; ++i) {
    ComPtr<IMMDevice> device;
    ComPtr<IPropertyStore> properties;
    if (SUCCEEDED(devices->Item(i, &device)) && SUCCEEDED(device->OpenPropertyStore(STGM_READ, &properties)) &&
        matches(properties.Get(), PKEY_DeviceInterface_FriendlyName, L"VB-Audio Virtual Cable") &&
        matches(properties.Get(), PKEY_Device_DeviceDesc, L"CABLE Input"))
      return device;
  }
  return {};
}

class Microphone final : public Playback
{
public:
  ~Microphone() override
  {
    if (m_started)
      m_client->Stop();
    m_render.Reset();
    m_client.Reset();
    if (SUCCEEDED(m_com))
      CoUninitialize();
  }

  bool open(uint32_t rate)
  {
    if (FAILED(m_com) && m_com != RPC_E_CHANGED_MODE)
      return false;
    auto device = cableInput();
    m_frames = rate / 100;
    const WAVEFORMATEX format{WAVE_FORMAT_PCM, 2, rate, rate * kFrameBytes, kFrameBytes, 16, 0};
    constexpr DWORD flags = AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM | AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY;
    return device &&
           SUCCEEDED(device->Activate(
               __uuidof(IAudioClient), CLSCTX_ALL, nullptr, reinterpret_cast<void **>(m_client.GetAddressOf())
           )) &&
           SUCCEEDED(m_client->Initialize(AUDCLNT_SHAREMODE_SHARED, flags, kWindow * 100000, 0, &format, nullptr)) &&
           SUCCEEDED(m_client->GetBufferSize(&m_capacity)) && m_capacity >= m_frames &&
           SUCCEEDED(m_client->GetService(IID_PPV_ARGS(&m_render)));
  }

  bool play(const Packet &packet) override
  {
    UINT32 queued = 0;
    if (packet.size != m_frames * kFrameBytes || FAILED(m_client->GetCurrentPadding(&queued)))
      return false;
    if (queued + m_frames > std::min(m_capacity, m_frames * kWindow))
      return true;
    BYTE *data = nullptr;
    if (FAILED(m_render->GetBuffer(m_frames, &data)))
      return false;
    std::memcpy(data, packet.data.data(), packet.size);
    if (FAILED(m_render->ReleaseBuffer(m_frames, 0)))
      return false;
    if (!m_started && queued + 2 * m_frames > std::min(m_capacity, m_frames * 3)) {
      m_started = SUCCEEDED(m_client->Start());
      return m_started;
    }
    return true;
  }

private:
  const HRESULT m_com = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
  ComPtr<IAudioClient> m_client;
  ComPtr<IAudioRenderClient> m_render;
  UINT32 m_frames = 0;
  UINT32 m_capacity = 0;
  bool m_started = false;
};
} // namespace

std::unique_ptr<Playback> openMicrophone(uint32_t rate)
{
  auto microphone = std::make_unique<Microphone>();
  if (!microphone->open(rate))
    return {};
  return microphone;
}
} // namespace deskflow::audio
