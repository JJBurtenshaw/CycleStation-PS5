/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The screen's picture for the PS VR2 headset (RedStation: the interface in the headset, src/platform/vr/vr.cpp).
 *
 * While it's wanted (vkp_mirror_want), every other frame's finished picture is scaled down on the GPU, after the frame's
 * own drawing, to MIRROR_W x MIRROR_H (a blit with linear filtering, into an image of its own, then copied to a
 * host-visible buffer: one per frame in flight). When that frame's fence is next waited on (vkp_begin_frame), its
 * picture is copied out for the headset's thread, which takes it with vkp_mirror_copy. The screen's images are made
 * with TRANSFER_SRC where the display offers it (create_swapchain); where it doesn't, there is no mirror and the
 * headset shows its plain screen. */
#define MIRROR_W 960
#define MIRROR_H 540

static struct
{
    bool supported; /* the screen's images can be copied from */
    bool wanted;
    VkImage image[FRAMES];
    VkDeviceMemory image_memory[FRAMES];
    VkBuffer buffer[FRAMES];
    VkDeviceMemory buffer_memory[FRAMES];
    void *map[FRAMES];
    bool recorded[FRAMES];
    bool created, failed;
    unsigned tick;
} M;

static pthread_mutex_t mirror_lock = PTHREAD_MUTEX_INITIALIZER;
static uint8_t *mirror_latest;  /* the newest picture, RGBA, for vkp_mirror_copy */
static uint32_t mirror_serial;  /* counts the pictures (0: none yet) */

static void mirror_destroy(void)
{
    for (int f = 0; f < FRAMES; ++f)
    {
        if (M.buffer[f])
            vkDestroyBuffer(V.device, M.buffer[f], NULL);
        if (M.buffer_memory[f])
            vkFreeMemory(V.device, M.buffer_memory[f], NULL);
        if (M.image[f])
            vkDestroyImage(V.device, M.image[f], NULL);
        if (M.image_memory[f])
            vkFreeMemory(V.device, M.image_memory[f], NULL);
        M.buffer[f] = VK_NULL_HANDLE;
        M.buffer_memory[f] = M.image_memory[f] = VK_NULL_HANDLE;
        M.image[f] = VK_NULL_HANDLE;
        M.map[f] = NULL;
        M.recorded[f] = false;
    }
    M.created = false;
}

static bool mirror_create(void)
{
    if (M.created)
        return true;
    if (M.failed)
        return false;
    for (int f = 0; f < FRAMES; ++f)
    {
        VkImageCreateInfo image = {VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
        image.imageType = VK_IMAGE_TYPE_2D;
        image.format = VK_FORMAT_R8G8B8A8_UNORM;
        image.extent = (VkExtent3D){MIRROR_W, MIRROR_H, 1};
        image.mipLevels = image.arrayLayers = 1;
        image.samples = VK_SAMPLE_COUNT_1_BIT;
        image.tiling = VK_IMAGE_TILING_OPTIMAL;
        image.usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
        VkBufferCreateInfo buffer = {VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
        buffer.size = (VkDeviceSize)MIRROR_W * MIRROR_H * 4;
        buffer.usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT;
        VkMemoryRequirements req;
        if (vkCreateImage(V.device, &image, NULL, &M.image[f]) != VK_SUCCESS)
            goto fail;
        vkGetImageMemoryRequirements(V.device, M.image[f], &req);
        if (!allocate(req, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, &M.image_memory[f]) ||
            vkBindImageMemory(V.device, M.image[f], M.image_memory[f], 0) != VK_SUCCESS ||
            vkCreateBuffer(V.device, &buffer, NULL, &M.buffer[f]) != VK_SUCCESS)
            goto fail;
        vkGetBufferMemoryRequirements(V.device, M.buffer[f], &req);
        if (!allocate(req, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                      &M.buffer_memory[f]) ||
            vkBindBufferMemory(V.device, M.buffer[f], M.buffer_memory[f], 0) != VK_SUCCESS ||
            vkMapMemory(V.device, M.buffer_memory[f], 0, VK_WHOLE_SIZE, 0, &M.map[f]) != VK_SUCCESS)
            goto fail;
    }
    if (!mirror_latest)
        mirror_latest = malloc((size_t)MIRROR_W * MIRROR_H * 4);
    if (!mirror_latest)
        goto fail;
    M.created = true;
    SwanStationPS5_log("vulkan: the screen mirrored for the headset (%dx%d)", MIRROR_W, MIRROR_H);
    return true;
fail:
    mirror_destroy();
    M.failed = true;
    SwanStationPS5_log("vulkan: no mirror of the screen for the headset (out of memory)");
    return false;
}

/* After the frame's render pass, in its command buffer: the screen's image (PRESENT_SRC) scaled into this frame's
 * mirror image and copied into its buffer, then back to PRESENT_SRC */
static void mirror_record(VkCommandBuffer cb, int f, VkImage screen)
{
    M.recorded[f] = false;
    if (!M.wanted || !M.supported || (++M.tick & 1) || !mirror_create())
        return;
    barrier(cb, screen, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
            VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, VK_ACCESS_TRANSFER_READ_BIT,
            VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT);
    barrier(cb, M.image[f], VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 0,
            VK_ACCESS_TRANSFER_WRITE_BIT, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT);
    VkImageBlit blit = {0};
    blit.srcSubresource.aspectMask = blit.dstSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    blit.srcSubresource.layerCount = blit.dstSubresource.layerCount = 1;
    blit.srcOffsets[1] = (VkOffset3D){(int32_t)V.extent.width, (int32_t)V.extent.height, 1};
    blit.dstOffsets[1] = (VkOffset3D){MIRROR_W, MIRROR_H, 1};
    vkCmdBlitImage(cb, screen, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, M.image[f], VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1,
                   &blit, VK_FILTER_LINEAR);
    barrier(cb, screen, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR, VK_ACCESS_TRANSFER_READ_BIT,
            0, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT);
    barrier(cb, M.image[f], VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
            VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_TRANSFER_READ_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT,
            VK_PIPELINE_STAGE_TRANSFER_BIT);
    VkBufferImageCopy copy = {0};
    copy.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    copy.imageSubresource.layerCount = 1;
    copy.imageExtent = (VkExtent3D){MIRROR_W, MIRROR_H, 1};
    vkCmdCopyImageToBuffer(cb, M.image[f], VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, M.buffer[f], 1, &copy);
    VkMemoryBarrier host = {VK_STRUCTURE_TYPE_MEMORY_BARRIER};
    host.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    host.dstAccessMask = VK_ACCESS_HOST_READ_BIT;
    vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_HOST_BIT, 0, 1, &host, 0, NULL, 0, NULL);
    M.recorded[f] = true;
}

/* That frame's fence has signalled (vkp_begin_frame): its picture, if it made one, to the headset */
static void mirror_collect(int f)
{
    if (!M.recorded[f] || !M.map[f])
        return;
    M.recorded[f] = false;
    pthread_mutex_lock(&mirror_lock);
    memcpy(mirror_latest, M.map[f], (size_t)MIRROR_W * MIRROR_H * 4);
    if (++mirror_serial == 0)
        mirror_serial = 1;
    pthread_mutex_unlock(&mirror_lock);
}

void vkp_mirror_want(bool on)
{
    M.wanted = on;
}

uint32_t vkp_mirror_copy(uint8_t *rgba, int *w, int *h, uint32_t known)
{
    pthread_mutex_lock(&mirror_lock);
    const uint32_t serial = mirror_latest ? mirror_serial : 0;
    if (serial && serial != known)
        memcpy(rgba, mirror_latest, (size_t)MIRROR_W * MIRROR_H * 4);
    pthread_mutex_unlock(&mirror_lock);
    *w = MIRROR_W;
    *h = MIRROR_H;
    return serial;
}
