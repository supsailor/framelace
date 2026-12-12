// Windows-only, render-thread owned. The D3D11 video processor requests NVIDIA
// super resolution. Success means the driver accepted the request, not that
// the driver's internal neural pass ran. No image ever goes through the CPU.
#pragma once
#include <d3d11_4.h>
#include <dxgi1_2.h>
#include <wrl/client.h>
#include <cstring>
#include <memory>
#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dxgi.lib")

class RtxVideoBridge final {
    template<class T> using Ptr = Microsoft::WRL::ComPtr<T>;
    struct Surface {
        Ptr<ID3D11Texture2D> texture;
        Ptr<ID3D11Fence> fence;
        VkImage image = VK_NULL_HANDLE;
        VkDeviceMemory memory = VK_NULL_HANDLE;
        VkSemaphore ready = VK_NULL_HANDLE;
        uint64_t value = 0;
        pl_tex tex = nullptr;
    };
    pl_vulkan vk;
    int iw, ih, ow, oh;
    Ptr<ID3D11Device5> device;
    Ptr<ID3D11DeviceContext4> ctx;
    Ptr<ID3D11VideoDevice> video;
    Ptr<ID3D11VideoContext> vc;
    Surface src, dst;
    Ptr<ID3D11Texture2D> nv12;
    struct Pass {
        Ptr<ID3D11VideoProcessorEnumerator> caps;
        Ptr<ID3D11VideoProcessor> processor;
        Ptr<ID3D11VideoProcessorInputView> input;
        Ptr<ID3D11VideoProcessorOutputView> output;
    } convert, scale;
    UINT frameIndex = 0;
    bool ok = false;

    template<class T> T proc(const char *name) const {
        return reinterpret_cast<T>(vk->get_proc_addr(vk->instance, name));
    }
    bool extended(const char *name) const {
        for (int i = 0; i < vk->num_extensions; ++i)
            if (!std::strcmp(vk->extensions[i], name)) return true;
        return false;
    }
#define RTX_HR(expr) do { const HRESULT hr_ = (expr); if (FAILED(hr_)) { \
    qWarning() << "RTX VSR:" << #expr << Qt::hex << quint32(hr_); return false; } } while (0)
#define RTX_VK(expr) do { const VkResult vr_ = (expr); if (vr_ != VK_SUCCESS) { \
    qWarning() << "RTX VSR:" << #expr << int(vr_); return false; } } while (0)
#define RTX_LOAD(name) auto name = proc<PFN_##name>(#name); if (!name) return false

    bool setupDevice() {
        if (!extended("VK_KHR_external_memory_win32") ||
            !extended("VK_KHR_external_semaphore_win32")) return false;
        RTX_LOAD(vkGetPhysicalDeviceProperties2);
        VkPhysicalDeviceIDProperties id{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ID_PROPERTIES};
        VkPhysicalDeviceProperties2 props{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2};
        props.pNext = &id;
        vkGetPhysicalDeviceProperties2(vk->phys_device, &props);
        if (!id.deviceLUIDValid || props.properties.vendorID != 0x10de) return false;
        Ptr<IDXGIFactory1> factory;
        RTX_HR(CreateDXGIFactory1(IID_PPV_ARGS(factory.GetAddressOf())));
        for (UINT i = 0; ; ++i) {
            Ptr<IDXGIAdapter1> adapter;
            RTX_HR(factory->EnumAdapters1(i, &adapter));
            DXGI_ADAPTER_DESC1 desc{};
            RTX_HR(adapter->GetDesc1(&desc));
            if (std::memcmp(&desc.AdapterLuid, id.deviceLUID, sizeof(LUID))) continue;
            Ptr<ID3D11Device> base;
            Ptr<ID3D11DeviceContext> immediate;
            RTX_HR(D3D11CreateDevice(adapter.Get(), D3D_DRIVER_TYPE_UNKNOWN, nullptr,
                D3D11_CREATE_DEVICE_VIDEO_SUPPORT | D3D11_CREATE_DEVICE_BGRA_SUPPORT,
                nullptr, 0, D3D11_SDK_VERSION, &base, nullptr, &immediate));
            RTX_HR(base.As(&device));
            RTX_HR(base.As(&video));
            RTX_HR(immediate.As(&ctx));
            RTX_HR(immediate.As(&vc));
            return true;
        }
    }

    bool texture(int w, int h, DXGI_FORMAT fmt, bool share, Ptr<ID3D11Texture2D>& out) {
        D3D11_TEXTURE2D_DESC t{};
        t.Width = w; t.Height = h;
        t.ArraySize = t.MipLevels = t.SampleDesc.Count = 1;
        t.Format = fmt;
        t.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
        if (share) t.MiscFlags = D3D11_RESOURCE_MISC_SHARED;
        RTX_HR(device->CreateTexture2D(&t, nullptr, &out));
        return true;
    }

    bool surface(Surface& s, int w, int h) {
        RTX_LOAD(vkCreateImage);
        RTX_LOAD(vkGetImageMemoryRequirements);
        RTX_LOAD(vkGetMemoryWin32HandlePropertiesKHR);
        RTX_LOAD(vkAllocateMemory);
        RTX_LOAD(vkBindImageMemory);
        RTX_LOAD(vkCreateSemaphore);
        RTX_LOAD(vkImportSemaphoreWin32HandleKHR);
        if (!texture(w,h,DXGI_FORMAT_R8G8B8A8_UNORM,true,s.texture)) return false;
        Ptr<IDXGIResource> dx;
        RTX_HR(s.texture.As(&dx));
        HANDLE kmt = nullptr; // legacy KMT handle belongs to the texture
        RTX_HR(dx->GetSharedHandle(&kmt));
        constexpr auto kind = VK_EXTERNAL_MEMORY_HANDLE_TYPE_D3D11_TEXTURE_KMT_BIT;
        VkExternalMemoryImageCreateInfo external{VK_STRUCTURE_TYPE_EXTERNAL_MEMORY_IMAGE_CREATE_INFO};
        external.handleTypes = kind;
        VkImageCreateInfo info{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
        info.pNext = &external;
        info.imageType = VK_IMAGE_TYPE_2D;
        info.format = VK_FORMAT_R8G8B8A8_UNORM;
        info.extent = {UINT(w), UINT(h), 1};
        info.mipLevels = info.arrayLayers = 1;
        info.samples = VK_SAMPLE_COUNT_1_BIT;
        info.usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
        uint32_t families[3]{};
        UINT count = 0;
        for (auto q : {vk->queue_graphics, vk->queue_transfer, vk->queue_compute}) {
            if (q.count && std::find(families, families+count, q.index) == families+count)
                families[count++] = q.index;
        }
        if (count > 1) {
            info.sharingMode = VK_SHARING_MODE_CONCURRENT;
            info.queueFamilyIndexCount = count;
            info.pQueueFamilyIndices = families;
        }
        RTX_VK(vkCreateImage(vk->device, &info, nullptr, &s.image));
        VkMemoryRequirements req{};
        vkGetImageMemoryRequirements(vk->device,s.image,&req);
        VkMemoryWin32HandlePropertiesKHR hp{VK_STRUCTURE_TYPE_MEMORY_WIN32_HANDLE_PROPERTIES_KHR};
        RTX_VK(vkGetMemoryWin32HandlePropertiesKHR(vk->device,kind,kmt,&hp));
        const auto mask = hp.memoryTypeBits & req.memoryTypeBits;
        if (!mask) return false;
        VkMemoryDedicatedAllocateInfo dedicated{VK_STRUCTURE_TYPE_MEMORY_DEDICATED_ALLOCATE_INFO};
        dedicated.image = s.image;
        VkImportMemoryWin32HandleInfoKHR importInfo{VK_STRUCTURE_TYPE_IMPORT_MEMORY_WIN32_HANDLE_INFO_KHR};
        importInfo.handleType = kind;
        importInfo.handle = kmt;
        importInfo.pNext = &dedicated;
        VkMemoryAllocateInfo alloc{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
        alloc.pNext = &importInfo;
        alloc.allocationSize = req.size;
        while (!(mask & (1u << alloc.memoryTypeIndex))) ++alloc.memoryTypeIndex;
        RTX_VK(vkAllocateMemory(vk->device,&alloc,nullptr,&s.memory));
        RTX_VK(vkBindImageMemory(vk->device,s.image,s.memory,0));

        VkSemaphoreTypeCreateInfo type{VK_STRUCTURE_TYPE_SEMAPHORE_TYPE_CREATE_INFO};
        type.semaphoreType = VK_SEMAPHORE_TYPE_TIMELINE;
        VkSemaphoreCreateInfo sem{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
        sem.pNext = &type;
        RTX_VK(vkCreateSemaphore(vk->device,&sem,nullptr,&s.ready));
        RTX_HR(device->CreateFence(0,D3D11_FENCE_FLAG_SHARED,IID_PPV_ARGS(s.fence.GetAddressOf())));
        HANDLE nt = nullptr;
        RTX_HR(s.fence->CreateSharedHandle(nullptr,GENERIC_ALL,nullptr,&nt));
        VkImportSemaphoreWin32HandleInfoKHR fenceImport{VK_STRUCTURE_TYPE_IMPORT_SEMAPHORE_WIN32_HANDLE_INFO_KHR};
        fenceImport.semaphore = s.ready;
        fenceImport.handleType = VK_EXTERNAL_SEMAPHORE_HANDLE_TYPE_D3D12_FENCE_BIT;
        fenceImport.handle = nt;
        const auto imported = vkImportSemaphoreWin32HandleKHR(vk->device,&fenceImport);
        CloseHandle(nt);
        RTX_VK(imported);
        struct pl_vulkan_wrap_params wrap{};
        wrap.image = s.image; wrap.width = w; wrap.height = h;
        wrap.format = info.format; wrap.usage = info.usage;
        s.tex = pl_vulkan_wrap(vk->gpu,&wrap);
        if (!s.tex) return false;
        struct pl_vulkan_release_params release{};
        release.tex = s.tex;
        release.qf = VK_QUEUE_FAMILY_IGNORED;
        release.layout = VK_IMAGE_LAYOUT_UNDEFINED;
        pl_vulkan_release_ex(vk->gpu,&release);
        return true;
    }

    bool pass(Pass& p, ID3D11Texture2D *from, ID3D11Texture2D *to, bool upscale) {
        D3D11_VIDEO_PROCESSOR_CONTENT_DESC spec{};
        spec.InputFrameFormat = D3D11_VIDEO_FRAME_FORMAT_PROGRESSIVE;
        spec.InputWidth = iw; spec.InputHeight = ih;
        spec.OutputWidth = upscale ? ow : iw;
        spec.OutputHeight = upscale ? oh : ih;
        spec.InputFrameRate = spec.OutputFrameRate = DXGI_RATIONAL{120,1};
        spec.Usage = D3D11_VIDEO_USAGE_PLAYBACK_NORMAL;
        RTX_HR(video->CreateVideoProcessorEnumerator(&spec,&p.caps));
        RTX_HR(video->CreateVideoProcessor(p.caps.Get(),0,&p.processor));
        D3D11_VIDEO_PROCESSOR_INPUT_VIEW_DESC in{};
        in.ViewDimension = D3D11_VPIV_DIMENSION_TEXTURE2D;
        D3D11_VIDEO_PROCESSOR_OUTPUT_VIEW_DESC out{};
        out.ViewDimension = D3D11_VPOV_DIMENSION_TEXTURE2D;
        RTX_HR(video->CreateVideoProcessorInputView(from,p.caps.Get(),&in,&p.input));
        RTX_HR(video->CreateVideoProcessorOutputView(to,p.caps.Get(),&out,&p.output));
        auto *vp = p.processor.Get();
        const RECT a{0,0,iw,ih}, b{0,0,LONG(spec.OutputWidth),LONG(spec.OutputHeight)};
        vc->VideoProcessorSetStreamFrameFormat(vp,0,D3D11_VIDEO_FRAME_FORMAT_PROGRESSIVE);
        vc->VideoProcessorSetStreamSourceRect(vp,0,TRUE,&a);
        vc->VideoProcessorSetStreamDestRect(vp,0,TRUE,&b);
        vc->VideoProcessorSetOutputTargetRect(vp,TRUE,&b);
        vc->VideoProcessorSetStreamAutoProcessingMode(vp,0,FALSE);
        Ptr<ID3D11VideoContext1> colors;
        RTX_HR(vc.As(&colors));
        constexpr auto rgb = DXGI_COLOR_SPACE_RGB_FULL_G22_NONE_P709;
        constexpr auto yuv = DXGI_COLOR_SPACE_YCBCR_STUDIO_G22_LEFT_P709;
        colors->VideoProcessorSetStreamColorSpace1(vp,0,upscale ? yuv : rgb);
        colors->VideoProcessorSetOutputColorSpace1(vp,upscale ? rgb : yuv);
        if (upscale) {
            // NVIDIA VP extension ABI as used by Chromium ToggleNvidiaVpSuperResolution.
            constexpr GUID nvidia = {0xd43ce1b3,0x1f4b,0x48ac,{0xba,0xee,0xc3,0xc2,0x53,0x75,0xe6,0xf7}};
            struct Request { UINT version, method, enabled; } request{1,2,1};
            const HRESULT result = vc->VideoProcessorSetStreamExtension(vp,0,&nvidia,sizeof(request),&request);
            if (result != S_OK) {
                qWarning() << "RTX VSR extension declined" << Qt::hex << quint32(result);
                return false;
            }
        }
        return true;
    }

    bool blit(Pass& p) {
        D3D11_VIDEO_PROCESSOR_STREAM stream{};
        stream.Enable = TRUE;
        stream.pInputSurface = p.input.Get();
        RTX_HR(vc->VideoProcessorBlt(p.processor.Get(),p.output.Get(),frameIndex,1,&stream));
        return true;
    }

    bool acquire(Surface& s) {
        struct pl_vulkan_hold_params h{};
        h.tex = s.tex; h.layout = VK_IMAGE_LAYOUT_GENERAL;
        h.qf = VK_QUEUE_FAMILY_EXTERNAL;
        h.semaphore = {s.ready,++s.value};
        if (!pl_vulkan_hold_ex(vk->gpu,&h)) return false;
        RTX_HR(ctx->Wait(s.fence.Get(),s.value));
        return true;
    }
    bool giveBack(Surface& s) {
        RTX_HR(ctx->Signal(s.fence.Get(),++s.value));
        struct pl_vulkan_release_params r{};
        r.tex = s.tex; r.layout = VK_IMAGE_LAYOUT_GENERAL;
        r.qf = VK_QUEUE_FAMILY_EXTERNAL;
        r.semaphore = {s.ready,s.value};
        pl_vulkan_release_ex(vk->gpu,&r);
        return true;
    }
    static pl_frame rgbFrame(pl_tex t) {
        pl_frame f{};
        f.num_planes = 1;
        auto& plane = f.planes[0];
        plane.texture = t;
        plane.components = 3;
        for (int i=0;i<3;++i) plane.component_mapping[i] = i;
        f.crop = {0,0,float(t->params.w),float(t->params.h)};
        f.color = pl_color_space_srgb;
        f.repr = pl_color_repr_rgb;
        f.repr.alpha = PL_ALPHA_NONE;
        return f;
    }
    bool run(pl_renderer renderer, const pl_frame& input, pl_frame& output) {
        auto intermediate = rgbFrame(src.tex);
        if (!pl_render_image(renderer,&input,&intermediate,&pl_render_fast_params)) return false;
        if (!acquire(src) || !acquire(dst)) return false;
        const bool sent = blit(convert) && blit(scale);
        const bool a = giveBack(src), b = giveBack(dst);
        ctx->Flush();
        if (!sent || !a || !b) return false;
        if (!frameIndex) qInfo() << "RTX VSR requested; video processor OK" << iw << ih << ow << oh;
        ++frameIndex;
        output = rgbFrame(dst.tex);
        return true;
    }
public:
    RtxVideoBridge(pl_vulkan v, int w, int h, int x, int y)
        : vk(v), iw(w), ih(h), ow(x), oh(y) {
        ok = setupDevice() && surface(src,iw,ih) && surface(dst,ow,oh)
            && texture(iw,ih,DXGI_FORMAT_NV12,false,nv12)
            && pass(convert,src.texture.Get(),nv12.Get(),false)
            && pass(scale,nv12.Get(),dst.texture.Get(),true);
        if (!ok) qWarning() << "RTX VSR unavailable; using existing spatial filter";
    }
    RtxVideoBridge(const RtxVideoBridge&) = delete;
    RtxVideoBridge& operator=(const RtxVideoBridge&) = delete;
    bool matches(pl_vulkan v,int w,int h,int x,int y) const {
        return vk==v && iw==w && ih==h && ow==x && oh==y;
    }
    bool process(pl_renderer renderer, const pl_frame& input, pl_frame& output) {
        if (!ok) return false;
        ok = run(renderer,input,output);
        if (!ok) qWarning() << "RTX VSR processing failed; falling back";
        return ok;
    }
    ~RtxVideoBridge() {
        if (ctx) ctx->Flush();
        pl_gpu_finish(vk->gpu);
        for (Surface *s : {&src,&dst}) pl_tex_destroy(vk->gpu,&s->tex);
        pl_gpu_finish(vk->gpu);
        for (Surface *s : {&src,&dst}) {
            if (s->ready) proc<PFN_vkDestroySemaphore>("vkDestroySemaphore")(vk->device,s->ready,nullptr);
            if (s->image) proc<PFN_vkDestroyImage>("vkDestroyImage")(vk->device,s->image,nullptr);
            if (s->memory) proc<PFN_vkFreeMemory>("vkFreeMemory")(vk->device,s->memory,nullptr);
        }
    }
#undef RTX_HR
#undef RTX_VK
#undef RTX_LOAD
};
