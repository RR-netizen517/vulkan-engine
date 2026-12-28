// compile_one <vert.spv> <frag.spv> <variant>
// One graphics pipeline, one process. State mirrors OctreeRaymarchRenderer.cpp (createTracePipeline /
// createSolidShadePipeline / createWaterShadePipeline), RendererUtils::buildFullscreenPipeline,
// SceneDescriptorLayout.cpp and VulkanApp::createLogicalDevice at dc7d8171.
#include <vulkan/vulkan.h>
#include <sys/resource.h>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <vector>
#define CK(x) do { VkResult r_ = (x); if (r_ != VK_SUCCESS) { fprintf(stderr, "FAIL %s = %d\n", #x, r_); return 3; } } while (0)
static std::vector<uint32_t> load(const char* p) {
    std::ifstream f(p, std::ios::binary | std::ios::ate);
    std::vector<uint32_t> v(size_t(f.tellg()) / 4); f.seekg(0); f.read((char*)v.data(), v.size() * 4); return v;
}
using B = VkDescriptorSetLayoutBinding;
static const VkShaderStageFlags V = VK_SHADER_STAGE_VERTEX_BIT, F = VK_SHADER_STAGE_FRAGMENT_BIT,
    G = VK_SHADER_STAGE_GEOMETRY_BIT, C = VK_SHADER_STAGE_COMPUTE_BIT,
    TC = VK_SHADER_STAGE_TESSELLATION_CONTROL_BIT, TE = VK_SHADER_STAGE_TESSELLATION_EVALUATION_BIT;
static const VkDescriptorType U = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, S = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
    I = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
int main(int argc, char** argv) {
    if (argc < 4) return 2;
    const char kind = argv[3][0];  // T, S or W
    VkApplicationInfo ai{VK_STRUCTURE_TYPE_APPLICATION_INFO}; ai.apiVersion = VK_API_VERSION_1_4;
    VkInstanceCreateInfo ici{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO}; ici.pApplicationInfo = &ai;
    VkInstance inst; CK(vkCreateInstance(&ici, nullptr, &inst));
    uint32_t n = 1; VkPhysicalDevice pd; vkEnumeratePhysicalDevices(inst, &n, &pd); if (!n) return 3;
    VkPhysicalDeviceProperties props; vkGetPhysicalDeviceProperties(pd, &props);
    VkPhysicalDeviceFeatures sup; vkGetPhysicalDeviceFeatures(pd, &sup);
    VkPhysicalDeviceDescriptorBufferFeaturesEXT dbq{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DESCRIPTOR_BUFFER_FEATURES_EXT};
    VkPhysicalDeviceFeatures2 f2{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, &dbq}; vkGetPhysicalDeviceFeatures2(pd, &f2);
    fprintf(stderr, "device=%s api=%u.%u.%u driver=0x%x descriptorBuffer=%d\n", props.deviceName, VK_API_VERSION_MAJOR(props.apiVersion),
            VK_API_VERSION_MINOR(props.apiVersion), VK_API_VERSION_PATCH(props.apiVersion), props.driverVersion, dbq.descriptorBuffer);

    VkPhysicalDeviceFeatures df{};
    df.fillModeNonSolid = sup.fillModeNonSolid; df.wideLines = sup.wideLines; df.geometryShader = 1; df.tessellationShader = 1;
    df.samplerAnisotropy = 1; df.fragmentStoresAndAtomics = sup.fragmentStoresAndAtomics;
    df.vertexPipelineStoresAndAtomics = sup.vertexPipelineStoresAndAtomics; df.robustBufferAccess = 1; df.depthClamp = sup.depthClamp;
    df.multiDrawIndirect = sup.multiDrawIndirect; df.drawIndirectFirstInstance = sup.multiDrawIndirect;
    // harness-only: executable statistics query (RADV_DEBUG=shaderstats keeps the same data)
    VkPhysicalDevicePipelineExecutablePropertiesFeaturesKHR pe{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PIPELINE_EXECUTABLE_PROPERTIES_FEATURES_KHR}; pe.pipelineExecutableInfo = 1;
    VkPhysicalDeviceSynchronization2Features sy{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SYNCHRONIZATION_2_FEATURES, &pe}; sy.synchronization2 = 1;
    VkPhysicalDeviceShaderDemoteToHelperInvocationFeatures dm{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_DEMOTE_TO_HELPER_INVOCATION_FEATURES, &sy}; dm.shaderDemoteToHelperInvocation = 1;
    VkPhysicalDeviceDynamicRenderingFeatures dr{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DYNAMIC_RENDERING_FEATURES, &dm}; dr.dynamicRendering = 1;
    VkPhysicalDeviceVulkan11Features v11{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_FEATURES, &dr}; v11.shaderDrawParameters = 1;
    VkPhysicalDeviceVulkan12Features v12{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES, &v11};
    v12.drawIndirectCount = v12.descriptorIndexing = v12.timelineSemaphore = 1;
    v12.descriptorBindingUpdateUnusedWhilePending = v12.descriptorBindingStorageBufferUpdateAfterBind = 1;
    v12.descriptorBindingSampledImageUpdateAfterBind = v12.descriptorBindingStorageImageUpdateAfterBind = 1;
    v12.descriptorBindingUniformBufferUpdateAfterBind = v12.descriptorBindingUniformTexelBufferUpdateAfterBind = 1;
    v12.descriptorBindingStorageTexelBufferUpdateAfterBind = 1; v12.bufferDeviceAddress = dbq.descriptorBuffer;
    VkPhysicalDeviceVulkan14Features v14{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_4_FEATURES, &v12}; v14.dynamicRenderingLocalRead = v14.maintenance6 = 1;
    VkPhysicalDeviceDescriptorBufferFeaturesEXT dbe{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DESCRIPTOR_BUFFER_FEATURES_EXT, &v14}; dbe.descriptorBuffer = 1;
    std::vector<const char*> ext = {"VK_EXT_memory_budget", "VK_EXT_shader_demote_to_helper_invocation", "VK_KHR_pipeline_executable_properties"};
    if (dbq.descriptorBuffer) ext.push_back("VK_EXT_descriptor_buffer");
    float prio = 1; VkDeviceQueueCreateInfo q{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO}; q.queueCount = 1; q.pQueuePriorities = &prio;
    VkDeviceCreateInfo dci{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO}; dci.pNext = dbq.descriptorBuffer ? (void*)&dbe : (void*)&v14;
    dci.queueCreateInfoCount = 1; dci.pQueueCreateInfos = &q; dci.pEnabledFeatures = &df;
    dci.enabledExtensionCount = ext.size(); dci.ppEnabledExtensionNames = ext.data();
    VkDevice d; CK(vkCreateDevice(pd, &dci, nullptr, &d));

    const VkShaderStageFlags mapS = V | F | TC | TE | C;
    std::vector<B> s0 = {{0, U, 1, V | F | TC | TE | G}, {1, I, 1, F | TE}, {2, I, 1, F}, {3, I, 1, F | TE}, {5, S, 1, V | F | TC | TE}, {6, U, 1, V | F},
        {7, S, 1, V | F | TE | TC}, {12, I, 1, F}, {13, I, 1, F}, {27, U, 1, V | F | C | TC | TE}, {28, S, 1, V | F | TC | TE}, {29, I, 1, F},
        {30, I, 1, F}, {31, I, 1, F}, {32, I, 1, F}, {33, I, 1, F}, {14, I, 1, F}, {15, S, 1, F}, {16, S, 1, F}, {17, S, 1, F}, {18, S, 1, F | C}};
    for (uint32_t b = 42; b <= 48; ++b) s0.push_back({b, S, 1, mapS});
    std::vector<B> s1; if (kind != 'T') s1 = {{0, U, 1, F | C}, {1, S, 1, F | C}, {2, S, 1, F | C}, {3, S, 1, F | C}};
    std::vector<B> s2; for (uint32_t b = 0; b < 8; ++b) s2.push_back({b, S, 1, b ? F : (F | C)});
    std::vector<B> s3 = {{0, I, 1, F}, {1, I, 1, F}, {2, I, 1, F}, {3, S, 1, F}, {4, S, 1, F}};
    VkDescriptorSetLayout sl[4]; int k = 0;
    for (auto* b : {&s0, &s1, &s2, &s3}) {
        VkDescriptorSetLayoutCreateInfo ci{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO}; ci.bindingCount = b->size(); ci.pBindings = b->data();
        CK(vkCreateDescriptorSetLayout(d, &ci, nullptr, &sl[k++]));
    }
    VkPushConstantRange pr{F, 0, 72};
    VkPipelineLayoutCreateInfo pli{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO}; pli.setLayoutCount = 4; pli.pSetLayouts = sl; pli.pushConstantRangeCount = 1; pli.pPushConstantRanges = &pr;
    VkPipelineLayout pl; CK(vkCreatePipelineLayout(d, &pli, nullptr, &pl));

    VkPipelineShaderStageCreateInfo st[2]{}; std::vector<uint32_t> code[2] = {load(argv[1]), load(argv[2])};
    for (int i = 0; i < 2; ++i) {
        VkShaderModuleCreateInfo m{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO}; m.codeSize = code[i].size() * 4; m.pCode = code[i].data();
        st[i].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO; st[i].stage = i ? VK_SHADER_STAGE_FRAGMENT_BIT : VK_SHADER_STAGE_VERTEX_BIT; st[i].pName = "main";
        CK(vkCreateShaderModule(d, &m, nullptr, &st[i].module));
    }
    VkPipelineVertexInputStateCreateInfo vi{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    VkPipelineInputAssemblyStateCreateInfo ia{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO}; ia.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    VkPipelineViewportStateCreateInfo vp{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO}; vp.viewportCount = vp.scissorCount = 1;
    VkPipelineRasterizationStateCreateInfo rs{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO}; rs.lineWidth = 1; rs.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
    VkPipelineMultisampleStateCreateInfo ms{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO}; ms.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
    VkPipelineDepthStencilStateCreateInfo ds{VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO}; ds.depthTestEnable = 1;
    ds.depthWriteEnable = kind == 'T'; ds.depthCompareOp = kind == 'T' ? VK_COMPARE_OP_LESS : VK_COMPARE_OP_GREATER;
    VkPipelineColorBlendAttachmentState ca{}; ca.colorWriteMask = 15; ca.srcColorBlendFactor = ca.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
    std::vector<VkFormat> fm = kind == 'T' ? std::vector<VkFormat>(3, VK_FORMAT_R32G32B32A32_SFLOAT) : std::vector<VkFormat>(1, VK_FORMAT_B8G8R8A8_SRGB);
    std::vector<VkPipelineColorBlendAttachmentState> cas(fm.size(), ca);
    VkPipelineColorBlendStateCreateInfo cb{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO}; cb.attachmentCount = cas.size(); cb.pAttachments = cas.data();
    VkDynamicState dy[2] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
    VkPipelineDynamicStateCreateInfo dyn{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO}; dyn.dynamicStateCount = 2; dyn.pDynamicStates = dy;
    VkPipelineRenderingCreateInfo ri{VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO}; ri.colorAttachmentCount = fm.size(); ri.pColorAttachmentFormats = fm.data(); ri.depthAttachmentFormat = VK_FORMAT_D32_SFLOAT;
    VkGraphicsPipelineCreateInfo pi{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO, &ri};
    pi.flags = VK_PIPELINE_CREATE_CAPTURE_STATISTICS_BIT_KHR;
    pi.stageCount = 2; pi.pStages = st; pi.pVertexInputState = &vi; pi.pInputAssemblyState = &ia; pi.pViewportState = &vp; pi.pRasterizationState = &rs;
    pi.pMultisampleState = &ms; pi.pDepthStencilState = &ds; pi.pColorBlendState = &cb; pi.pDynamicState = &dyn; pi.layout = pl;
    auto t0 = std::chrono::steady_clock::now(); VkPipeline p;
    VkResult r = vkCreateGraphicsPipelines(d, VK_NULL_HANDLE, 1, &pi, nullptr, &p);
    double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    rusage ru; getrusage(RUSAGE_SELF, &ru);
    printf("wall_s=%.3f\nrss_mb=%.0f\nvkresult=%d\n", s, ru.ru_maxrss / 1024.0, r);
    if (r != VK_SUCCESS) return 4;
    auto gp = (PFN_vkGetPipelineExecutablePropertiesKHR)vkGetDeviceProcAddr(d, "vkGetPipelineExecutablePropertiesKHR");
    auto gs = (PFN_vkGetPipelineExecutableStatisticsKHR)vkGetDeviceProcAddr(d, "vkGetPipelineExecutableStatisticsKHR");
    VkPipelineInfoKHR pinf{VK_STRUCTURE_TYPE_PIPELINE_INFO_KHR, nullptr, p}; uint32_t ne = 0; gp(d, &pinf, &ne, nullptr);
    std::vector<VkPipelineExecutablePropertiesKHR> ep(ne, {VK_STRUCTURE_TYPE_PIPELINE_EXECUTABLE_PROPERTIES_KHR}); gp(d, &pinf, &ne, ep.data());
    for (uint32_t e = 0; e < ne; ++e) {
        if (!(ep[e].stages & F)) continue;
        printf("subgroup=%u\n", ep[e].subgroupSize);
        VkPipelineExecutableInfoKHR ei{VK_STRUCTURE_TYPE_PIPELINE_EXECUTABLE_INFO_KHR, nullptr, p, e}; uint32_t ns = 0; gs(d, &ei, &ns, nullptr);
        std::vector<VkPipelineExecutableStatisticKHR> v(ns, {VK_STRUCTURE_TYPE_PIPELINE_EXECUTABLE_STATISTIC_KHR}); gs(d, &ei, &ns, v.data());
        for (auto& x : v) printf("%s=%llu\n", x.name, (unsigned long long)x.value.u64);
    }
    fflush(stdout); _Exit(0);
}
