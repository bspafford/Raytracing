/*
#include "denoiser.h"

#include <NRI.h>
#include <Extensions/NRIHelper.h>
#include <Extensions/NRIWrapperD3D12.h>

#include <NRD.h>
#include <NRDIntegration.hpp>

#include "Texture.h"

nrd::Integration NRD = {};

// Converts an app-side texture into an NRD resource
nrd::Resource GetNrdResource(Texture& myTexture) {
    nrd::Resource resource = {};
    resource.d3d12.resource = myTexture.GetD3D12Resource();
    resource.d3d12.format = myTexture.GetFormat();
    resource.userArg = &myTexture;
    resource.state = myTexture->state; // "last after" state

    return resource;
}

Denoiser::~Denoiser() {
    NRD.Destroy();
}

void Denoiser::Init() {
    nri::QueueFamilyD3D12Desc queueFamilyD3D12Desc = {};
    queueFamilyD3D12Desc.d3d12Queues = &d3d12Queue;
    queueFamilyD3D12Desc.queueNum = 1;
    queueFamilyD3D12Desc.queueType = nri::QueueType::GRAPHICS; // or COMPUTE

    nri::DeviceCreationD3D12Desc deviceCreationD3D12Desc = {};
    deviceCreationD3D12Desc.d3d12Device = d3d12Device;
    deviceCreationD3D12Desc.queueFamilies = &queueFamilyD3D12Desc;
    deviceCreationD3D12Desc.queueFamilyNum = 1;

    const nrd::DenoiserDesc denoiserDescs[] =
    {
        // Put needed denoisers here...
        { identifier1, nrd::Denoiser::AAA },
        { identifier2, nrd::Denoiser::BBB },
    };

    nrd::InstanceCreationDesc instanceCreationDesc = {};
    instanceCreationDesc.denoisers = denoiserDescs;
    instanceCreationDesc.denoisersNum = 2;

    nrd::IntegrationCreationDesc integrationCreationDesc = {};
    strncpy(integrationCreationDesc.name, "NRD", sizeof(integrationCreationDesc.name));
    integrationCreationDesc.queuedFrameNum = 3; // i.e. number of frames "in-flight"
    integrationCreationDesc.enableWholeLifetimeDescriptorCaching = false; // safer, but unrecommended
    integrationCreationDesc.autoWaitForIdle = true; // for lazy people

    // NRD itself is flexible and supports any kind of dynamic resolution scaling, but NRD INTEGRATION pre-
    // allocates resources with statically defined dimensions. DRS is only supported by adjusting the viewport
    // via "CommonSettings::rectSize"
    integrationCreationDesc.resourceWidth = resourceWidth;
    integrationCreationDesc.resourceHeight = resourceHeight;

    // Also NRD needs to be recreated on "resize"
    nrd::Result result = NRD.RecreateD3D12(integrationCreationDesc, instanceCreationDesc, deviceCreationD3D12Desc);
}

void Denoiser::Prepare() {
    // Must be called once on a frame start
    NRD.NewFrame();

    // Set common settings
    nrd::CommonSettings commonSettings = {};
    PopulateCommonSettings(commonSettings);

    NRD.SetCommonSettings(commonSettings);

    // Set settings for denoisers
    nrd::AaaSettings settings1 = {};
    PopulateAaaSettings(settings1);

    NRD.SetDenoiserSettings(identifier1, &settings1);

    nrd::BbbSettings settings2 = {};
    PopulateBbbSettings(settings2);

    NRD.SetDenoiserSettings(identifier2, &settings2);
}

void Denoiser::Render() {
    // Fill resource snapshot
    nrd::ResourceSnapshot resourceSnapshot = {};
    {
        resourceSnapshot.restoreInitialState = true; // simpler, but unrecommended

        // Common
        resourceSnapshot.SetResource(nrd::ResourceType::IN_MV, GetNrdResource(myTexture_Mv));
        resourceSnapshot.SetResource(nrd::ResourceType::IN_NORMAL_ROUGHNESS, GetNrdResource(myTexture_NormalRoughness));
        resourceSnapshot.SetResource(nrd::ResourceType::IN_VIEWZ, GetNrdResource(myTexture_ViewZ));

        // Denoiser specific
        ...
    }

    // Denoise
    nri::CommandBufferD3D12Desc commandBufferD3D12Desc = {};
    commandBufferD3D12Desc.d3d12CommandList = d3d12CommandList;

    const nrd::Identifier denoisers[] = { identifier1, identifier2 };
    m_NRD.DenoiseD3D12(denoisers, 2, commandBufferD3D12Desc, resourceSnapshot);

    // Update state
    if (!resourceSnapshot.restoreInitialState) {
        for (size_t i = 0; i < resourceSnapshot.uniqueNum; i++)
        {
            // use "resourceSnapshot.unique[i].userArg" to get access to an app-side resource and update its state to "resourceSnapshot.unique[i].state"
        }
    }
}
*/