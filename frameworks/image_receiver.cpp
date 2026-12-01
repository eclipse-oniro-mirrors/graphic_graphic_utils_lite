/*
 * Copyright (c) 2026 Huawei Device Co., Ltd.
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#include "gfx_utils/image_receiver.h"

#include <new>

#include "surface.h"
#include "surface_buffer.h"

struct OH_ImageReceiver {
    OHOS::Surface* surface;
    OH_ImageReceiver_OnBufferAvailable callback;
    void* context;
    void* bridge;  // Callback bridge (internal type).
};

struct OH_ImageReceiver_Buffer {
    OHOS::SurfaceBuffer* buffer;
    // Frame copy; valid until ReleaseBuffer.
    GraphicFrame frame;
};

namespace OHOS {
namespace {

class CallbackBridge : public IBufferConsumerListener {
public:
    explicit CallbackBridge(::OH_ImageReceiver* owner) : owner_(owner) {}

    ~CallbackBridge()
    {
        owner_ = nullptr;
    }

    void OnBufferAvailable() override
    {
        if (owner_ != nullptr && owner_->callback != nullptr) {
            owner_->callback(owner_, owner_->context);
        }
    }

private:
    ::OH_ImageReceiver* owner_;
};

} // namespace
} // namespace OHOS

OH_ImageReceiver* OH_ImageReceiver_Create(void)
{
    auto* surface = OHOS::Surface::CreateSurface();
    if (surface == nullptr) {
        return nullptr;
    }
    auto* receiver = new (std::nothrow) OH_ImageReceiver();
    if (receiver == nullptr) {
        delete surface;
        return nullptr;
    }
    receiver->surface = surface;
    receiver->callback = nullptr;
    receiver->context = nullptr;
    receiver->bridge = nullptr;

    auto* bridge = new (std::nothrow) OHOS::CallbackBridge(receiver);
    if (bridge == nullptr) {
        delete surface;
        delete receiver;
        return nullptr;
    }
    surface->RegisterConsumerListener(*bridge);
    receiver->bridge = bridge;
    return receiver;
}

uint64_t OH_ImageReceiver_GetSurfaceId(OH_ImageReceiver* receiver)
{
    if (receiver == nullptr) {
        return 0;
    }
    return receiver->surface->GetSurfaceId();
}

void OH_ImageReceiver_SetQueueSize(OH_ImageReceiver* receiver, uint8_t queueSize)
{
    if (receiver == nullptr) {
        return;
    }
    receiver->surface->SetQueueSize(queueSize);
}

void OH_ImageReceiver_RegisterCallback(OH_ImageReceiver* receiver,
    OH_ImageReceiver_OnBufferAvailable callback, void* context)
{
    if (receiver == nullptr) {
        return;
    }
    receiver->callback = callback;
    receiver->context = context;
}

int32_t OH_ImageReceiver_ReadBuffer(OH_ImageReceiver* receiver, OH_ImageReceiver_Buffer** buffer)
{
    if (receiver == nullptr || buffer == nullptr) {
        return OH_IMAGE_RECEIVER_INVALID_PARAM;
    }
    *buffer = nullptr;
    auto* sb = receiver->surface->AcquireBuffer();
    if (sb == nullptr) {
        return OH_IMAGE_RECEIVER_NO_BUFFER;
    }
    auto* ib = new (std::nothrow) OH_ImageReceiver_Buffer();
    if (ib == nullptr) {
        receiver->surface->ReleaseBuffer(sb);
        return OH_IMAGE_RECEIVER_INVALID_PARAM;
    }
    ib->buffer = sb;
    *buffer = ib;
    return OH_IMAGE_RECEIVER_OK;
}

int32_t OH_ImageReceiver_GetFrame(OH_ImageReceiver* receiver, OH_ImageReceiver_Buffer* buffer,
    const GraphicFrame** frame)
{
    if (receiver == nullptr || buffer == nullptr || frame == nullptr) {
        return OH_IMAGE_RECEIVER_INVALID_PARAM;
    }
    if (buffer->buffer == nullptr) {
        return OH_IMAGE_RECEIVER_BUFFER_NOT_VALID;
    }
    if (buffer->buffer->GetFrame(buffer->frame) != 0) {
        return OH_IMAGE_RECEIVER_BUFFER_NOT_VALID;
    }
    *frame = &buffer->frame;
    return OH_IMAGE_RECEIVER_OK;
}

int32_t OH_ImageReceiver_ReleaseBuffer(OH_ImageReceiver* receiver, OH_ImageReceiver_Buffer* buffer)
{
    if (receiver == nullptr || buffer == nullptr) {
        return OH_IMAGE_RECEIVER_INVALID_PARAM;
    }
    if (buffer->buffer == nullptr) {
        delete buffer;
        return OH_IMAGE_RECEIVER_BUFFER_NOT_VALID;
    }
    bool ok = receiver->surface->ReleaseBuffer(buffer->buffer);
    delete buffer;
    return ok ? OH_IMAGE_RECEIVER_OK : OH_IMAGE_RECEIVER_BUFFER_NOT_VALID;
}

void OH_ImageReceiver_Destroy(OH_ImageReceiver* receiver)
{
    if (receiver == nullptr) {
        return;
    }
    delete static_cast<OHOS::CallbackBridge*>(receiver->bridge);
    delete receiver->surface;
    delete receiver;
}
