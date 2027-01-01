// SPDX-License-Identifier: MIT
// Share Android's linear Vulkan swapchain with the VirGL compositor.
// NVIDIA cannot allocate GBM_BO_USE_RENDERING | GBM_BO_USE_LINEAR.
// Use a cached, coherent DMA-BUF instead of reading uncached VRAM on the CPU.
#include "presentation.h"
#include <epoxy/gl.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <vulkan/vulkan.h>

struct d4l_image {
    VkDeviceMemory memory;
    void *pixels;
    int fd;
    int width, height, bgra;
};
static VkInstance instance;
static VkDevice device;
static int cached_type = -1;
static PFN_vkGetMemoryFdKHR get_fd;

static int init_present(void) {
    if (device)
        return cached_type;
    VkApplicationInfo app = {.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
                             .apiVersion = VK_API_VERSION_1_1};
    VkInstanceCreateInfo create = {.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
                                   .pApplicationInfo = &app};
    if (!instance && vkCreateInstance(&create, NULL, &instance) != VK_SUCCESS)
        return -1;
    VkPhysicalDevice gpus[16];
    uint32_t count = 16;
    if (vkEnumeratePhysicalDevices(instance, &count, gpus) != VK_SUCCESS)
        return -1;
    for (uint32_t i = 0; i < count; i++) {
        VkPhysicalDeviceProperties props;
        vkGetPhysicalDeviceProperties(gpus[i], &props);
        if (props.vendorID != 0x10de)
            continue;
        VkPhysicalDeviceMemoryProperties memory;
        vkGetPhysicalDeviceMemoryProperties(gpus[i], &memory);
        const VkMemoryPropertyFlags wanted = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
                                             VK_MEMORY_PROPERTY_HOST_COHERENT_BIT |
                                             VK_MEMORY_PROPERTY_HOST_CACHED_BIT;
        for (uint32_t j = 0; j < memory.memoryTypeCount; j++) {
            if ((memory.memoryTypes[j].propertyFlags & wanted) != wanted)
                continue;
            const char *exts[] = {VK_KHR_EXTERNAL_MEMORY_FD_EXTENSION_NAME,
                                  VK_EXT_EXTERNAL_MEMORY_DMA_BUF_EXTENSION_NAME};
            const float priority = 1;
            VkDeviceQueueCreateInfo queue = {.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
                                             .queueCount = 1,
                                             .pQueuePriorities = &priority};
            VkDeviceCreateInfo dc = {.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
                                     .enabledExtensionCount = 2,
                                     .ppEnabledExtensionNames = exts,
                                     .queueCreateInfoCount = 1,
                                     .pQueueCreateInfos = &queue};
            if (vkCreateDevice(gpus[i], &dc, NULL, &device) != VK_SUCCESS)
                break;
            get_fd = (PFN_vkGetMemoryFdKHR)vkGetDeviceProcAddr(device, "vkGetMemoryFdKHR");
            if (get_fd)
                cached_type = j;
            return cached_type;
        }
    }
    return -1;
}
void d4l_image_destroy(struct d4l_image *image) {
    if (!image)
        return;
    if (image->fd >= 0)
        close(image->fd);
    if (image->pixels)
        vkUnmapMemory(device, image->memory);
    if (image->memory)
        vkFreeMemory(device, image->memory, NULL);
    free(image);
}
int d4l_image_export(struct d4l_image **image, unsigned width, unsigned height, int bgra) {
    if (!width || !height || width > 8192 || height > 8192)
        return -1;
    if (!*image) {
        int type = init_present();
        if (type < 0)
            return -1;
        struct d4l_image *item = calloc(1, sizeof(*item));
        if (!item)
            return -1;
        item->fd = -1;
        item->width = width;
        item->height = height;
        item->bgra = bgra;
        const size_t stride = (width * 4u + 63u) & ~63u;
        const size_t size = (stride * height + 65535u) & ~65535u;
        VkExportMemoryAllocateInfo em = {.sType = VK_STRUCTURE_TYPE_EXPORT_MEMORY_ALLOCATE_INFO,
                                         .handleTypes =
                                             VK_EXTERNAL_MEMORY_HANDLE_TYPE_DMA_BUF_BIT_EXT};
        VkMemoryAllocateInfo ai = {.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
                                   .pNext = &em,
                                   .allocationSize = size,
                                   .memoryTypeIndex = type};
        if (vkAllocateMemory(device, &ai, NULL, &item->memory) != VK_SUCCESS ||
            vkMapMemory(device, item->memory, 0, size, 0, &item->pixels) != VK_SUCCESS) {
            d4l_image_destroy(item);
            return -1;
        }
        memset(item->pixels, 0, size);
        VkMemoryGetFdInfoKHR info = {.sType = VK_STRUCTURE_TYPE_MEMORY_GET_FD_INFO_KHR,
                                     .memory = item->memory,
                                     .handleType = VK_EXTERNAL_MEMORY_HANDLE_TYPE_DMA_BUF_BIT_EXT};
        if (get_fd(device, &info, &item->fd) != VK_SUCCESS) {
            d4l_image_destroy(item);
            return -1;
        }
        *image = item;
    }
    return fcntl((*image)->fd, F_DUPFD_CLOEXEC, 0);
}

// The render server imports the fd for Venus. When SurfaceFlinger samples
// that buffer in VirGL, update the texture without inheriting GL unpack state.
void d4l_upload(struct d4l_image *image) {
    const GLenum params[] = {GL_UNPACK_ROW_LENGTH, GL_UNPACK_SKIP_ROWS, GL_UNPACK_SKIP_PIXELS,
                             GL_UNPACK_ALIGNMENT};
    const GLint tight[] = {(image->width + 15) & ~15, 0, 0, 4};
    GLint saved[4], unpack;
    glGetIntegerv(GL_PIXEL_UNPACK_BUFFER_BINDING, &unpack);
    glBindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);
    for (unsigned i = 0; i < 4; i++) {
        glGetIntegerv(params[i], &saved[i]);
        glPixelStorei(params[i], tight[i]);
    }
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, image->width, image->height,
                    image->bgra ? GL_BGRA : GL_RGBA, GL_UNSIGNED_BYTE, image->pixels);
    for (unsigned i = 0; i < 4; i++)
        glPixelStorei(params[i], saved[i]);
    glBindBuffer(GL_PIXEL_UNPACK_BUFFER, unpack);
}

void d4l_present_fini(void) {
    if (device)
        vkDestroyDevice(device, NULL);
    if (instance)
        vkDestroyInstance(instance, NULL);
    device = VK_NULL_HANDLE;
    instance = VK_NULL_HANDLE;
    cached_type = -1;
    get_fd = NULL;
}
