#include <stdio.h>
#include <stdlib.h>
#include <vulkan/vulkan.h>
#define CHECK(expr)                                                                                \
    do {                                                                                           \
        VkResult r = (expr);                                                                       \
        if (r != VK_SUCCESS) {                                                                     \
            printf("%s: error %d\n", #expr, r);                                                    \
            exit(1);                                                                               \
        }                                                                                          \
    } while (0)
static VkPhysicalDeviceMemoryProperties mem;
static VkDevice device;
static VkDeviceMemory alloc(VkMemoryRequirements req, VkMemoryPropertyFlags flags) {
    for (unsigned i = 0; i < mem.memoryTypeCount; i++) {
        if ((req.memoryTypeBits & (1u << i)) &&
            ((mem.memoryTypes[i].propertyFlags & flags) == flags)) {
            VkMemoryAllocateInfo a = {.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
                                      .allocationSize = req.size,
                                      .memoryTypeIndex = i};
            VkDeviceMemory m;
            CHECK(vkAllocateMemory(device, &a, 0, &m));
            return m;
        }
    }
    printf("No matching memory\n");
    exit(2);
}
#define W 256
#define H 128
int main(void) {
    VkInstance inst;
    VkInstanceCreateInfo ici = {.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
    CHECK(vkCreateInstance(&ici, 0, &inst));
    uint32_t n = 1;
    VkPhysicalDevice pd;
    CHECK(vkEnumeratePhysicalDevices(inst, &n, &pd));
    if (!n)
        exit(3);
    VkPhysicalDeviceProperties prop;
    vkGetPhysicalDeviceProperties(pd, &prop);
    printf("%d bit %s API %u.%u\n", (int)sizeof(void *) * 8, prop.deviceName,
           VK_VERSION_MAJOR(prop.apiVersion), VK_VERSION_MINOR(prop.apiVersion));
    vkGetPhysicalDeviceMemoryProperties(pd, &mem);
    float pr = 1;
    VkDeviceQueueCreateInfo qi = {.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
                                  .queueCount = 1,
                                  .pQueuePriorities = &pr};
    VkDeviceCreateInfo di = {.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
                             .queueCreateInfoCount = 1,
                             .pQueueCreateInfos = &qi};
    CHECK(vkCreateDevice(pd, &di, 0, &device));
    VkQueue q;
    vkGetDeviceQueue(device, 0, 0, &q);
    VkImageCreateInfo ii = {.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
                            .imageType = VK_IMAGE_TYPE_2D,
                            .format = VK_FORMAT_R8G8B8A8_UNORM,
                            .extent = {W, H, 1},
                            .mipLevels = 1,
                            .arrayLayers = 1,
                            .samples = VK_SAMPLE_COUNT_1_BIT,
                            .usage =
                                VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT};
    VkImage img;
    CHECK(vkCreateImage(device, &ii, 0, &img));
    VkMemoryRequirements req;
    vkGetImageMemoryRequirements(device, img, &req);
    VkDeviceMemory im = alloc(req, 0);
    CHECK(vkBindImageMemory(device, img, im, 0));
    VkBufferCreateInfo bi = {.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
                             .size = W * H * 4,
                             .usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT};
    VkBuffer buf;
    CHECK(vkCreateBuffer(device, &bi, 0, &buf));
    vkGetBufferMemoryRequirements(device, buf, &req);
    VkDeviceMemory bm =
        alloc(req, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
    CHECK(vkBindBufferMemory(device, buf, bm, 0));
    VkCommandPoolCreateInfo pi = {.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
    VkCommandPool pool;
    CHECK(vkCreateCommandPool(device, &pi, 0, &pool));
    VkCommandBufferAllocateInfo ai = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
                                      .commandPool = pool,
                                      .commandBufferCount = 1};
    VkCommandBuffer cmd;
    CHECK(vkAllocateCommandBuffers(device, &ai, &cmd));
    VkCommandBufferBeginInfo begin = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    CHECK(vkBeginCommandBuffer(cmd, &begin));
    VkImageMemoryBarrier b = {.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
                              .image = img,
                              .newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                              .dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT,
                              .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1}};
    vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0,
                         0, 0, 0, 0, 1, &b);
    VkClearColorValue color = {.float32 = {1, 0, 1, 1}};
    vkCmdClearColorImage(cmd, img, b.newLayout, &color, 1, &b.subresourceRange);
    b.oldLayout = b.newLayout;
    b.newLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
    b.srcAccessMask = b.dstAccessMask;
    b.dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
    vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0,
                         0, 0, 0, 1, &b);
    VkBufferImageCopy region = {.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1},
                                .imageExtent = {W, H, 1}};
    vkCmdCopyImageToBuffer(cmd, img, b.newLayout, buf, 1, &region);
    VkMemoryBarrier out = {.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER,
                           .srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT,
                           .dstAccessMask = VK_ACCESS_HOST_READ_BIT};
    vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_HOST_BIT, 0, 1,
                         &out, 0, 0, 0, 0);
    CHECK(vkEndCommandBuffer(cmd));
    VkSubmitInfo si = {
        .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1, .pCommandBuffers = &cmd};
    CHECK(vkQueueSubmit(q, 1, &si, 0));
    CHECK(vkQueueWaitIdle(q));
    void *ptr;
    CHECK(vkMapMemory(device, bm, 0, VK_WHOLE_SIZE, 0, &ptr));
    uint32_t *px = ptr;
    for (int i = 0; i < W * H; i++)
        if (px[i] != 0xffff00ffu) {
            printf("incorrect pixel %d: %x\n", i, px[i]);
            exit(4);
        }
    vkUnmapMemory(device, bm);
    vkDestroyCommandPool(device, pool, 0);
    vkDestroyImage(device, img, 0);
    vkDestroyBuffer(device, buf, 0);
    vkFreeMemory(device, bm, 0);
    vkFreeMemory(device, im, 0);
    vkDestroyDevice(device, 0);
    vkDestroyInstance(inst, 0);
    printf("PASS: %d RGBA pixels\n", W * H);
    return 0;
}
