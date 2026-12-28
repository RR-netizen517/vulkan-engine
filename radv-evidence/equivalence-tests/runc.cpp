// runc <shader.spv> <out.bin> <count>: dispatch a one-SSBO compute shader and dump the buffer
#include <vulkan/vulkan.h>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <vector>
#define CK(x) if((x)!=VK_SUCCESS){fprintf(stderr,"fail %s\n",#x);return 1;}
int main(int c,char**v){ uint32_t N=atoi(v[3]); std::ifstream f(v[1],std::ios::binary|std::ios::ate); std::vector<char> s(f.tellg()); f.seekg(0); f.read(s.data(),s.size());
VkApplicationInfo ai{VK_STRUCTURE_TYPE_APPLICATION_INFO};ai.apiVersion=VK_API_VERSION_1_3;VkInstanceCreateInfo ic{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};ic.pApplicationInfo=&ai;VkInstance in;CK(vkCreateInstance(&ic,0,&in));
uint32_t n=1;VkPhysicalDevice pd;vkEnumeratePhysicalDevices(in,&n,&pd);VkPhysicalDeviceProperties pp;vkGetPhysicalDeviceProperties(pd,&pp);fprintf(stderr,"%s\n",pp.deviceName);
float pr=1;VkDeviceQueueCreateInfo q{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};q.queueCount=1;q.pQueuePriorities=&pr;VkDeviceCreateInfo dc{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};dc.queueCreateInfoCount=1;dc.pQueueCreateInfos=&q;VkDevice d;CK(vkCreateDevice(pd,&dc,0,&d));VkQueue Q;vkGetDeviceQueue(d,0,0,&Q);
VkBufferCreateInfo bc{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};bc.size=N*4ull;bc.usage=VK_BUFFER_USAGE_STORAGE_BUFFER_BIT;VkBuffer b;CK(vkCreateBuffer(d,&bc,0,&b));VkMemoryRequirements mr;vkGetBufferMemoryRequirements(d,b,&mr);
VkPhysicalDeviceMemoryProperties mp;vkGetPhysicalDeviceMemoryProperties(pd,&mp);uint32_t t=0;for(;t<mp.memoryTypeCount;++t)if((mr.memoryTypeBits>>t&1)&&(mp.memoryTypes[t].propertyFlags&6)==6)break;
VkMemoryAllocateInfo ma{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,0,mr.size,t};VkDeviceMemory m;CK(vkAllocateMemory(d,&ma,0,&m));vkBindBufferMemory(d,b,m,0);
VkDescriptorSetLayoutBinding lb{0,VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,1,VK_SHADER_STAGE_COMPUTE_BIT,0};VkDescriptorSetLayoutCreateInfo lc{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,0,0,1,&lb};VkDescriptorSetLayout sl;CK(vkCreateDescriptorSetLayout(d,&lc,0,&sl));
VkPipelineLayoutCreateInfo pc{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};pc.setLayoutCount=1;pc.pSetLayouts=&sl;VkPipelineLayout pl;CK(vkCreatePipelineLayout(d,&pc,0,&pl));
VkShaderModuleCreateInfo sm{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};sm.codeSize=s.size();sm.pCode=(uint32_t*)s.data();VkShaderModule M;CK(vkCreateShaderModule(d,&sm,0,&M));
VkComputePipelineCreateInfo cp{VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO};cp.stage={VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,0,0,VK_SHADER_STAGE_COMPUTE_BIT,M,"main",0};cp.layout=pl;VkPipeline P;CK(vkCreateComputePipelines(d,0,1,&cp,0,&P));
VkDescriptorPoolSize ps{VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,1};VkDescriptorPoolCreateInfo dp{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,0,0,1,1,&ps};VkDescriptorPool D;CK(vkCreateDescriptorPool(d,&dp,0,&D));VkDescriptorSetAllocateInfo sa{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,0,D,1,&sl};VkDescriptorSet S;CK(vkAllocateDescriptorSets(d,&sa,&S));
VkDescriptorBufferInfo bi{b,0,VK_WHOLE_SIZE};VkWriteDescriptorSet w{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,0,S,0,0,1,VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,0,&bi,0};vkUpdateDescriptorSets(d,1,&w,0,0);
VkCommandPoolCreateInfo cc{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};VkCommandPool C;CK(vkCreateCommandPool(d,&cc,0,&C));VkCommandBufferAllocateInfo ca{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,0,C,VK_COMMAND_BUFFER_LEVEL_PRIMARY,1};VkCommandBuffer cb;CK(vkAllocateCommandBuffers(d,&ca,&cb));
VkCommandBufferBeginInfo be{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};vkBeginCommandBuffer(cb,&be);vkCmdBindPipeline(cb,VK_PIPELINE_BIND_POINT_COMPUTE,P);vkCmdBindDescriptorSets(cb,VK_PIPELINE_BIND_POINT_COMPUTE,pl,0,1,&S,0,0);vkCmdDispatch(cb,c>4?atoi(v[4]):N/64,1,1);vkEndCommandBuffer(cb);
VkSubmitInfo si{VK_STRUCTURE_TYPE_SUBMIT_INFO};si.commandBufferCount=1;si.pCommandBuffers=&cb;CK(vkQueueSubmit(Q,1,&si,0));CK(vkQueueWaitIdle(Q));
void*p;vkMapMemory(d,m,0,VK_WHOLE_SIZE,0,&p);FILE*o=fopen(v[2],"wb");fwrite(p,4,N,o);fclose(o);}
