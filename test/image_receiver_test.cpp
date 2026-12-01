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

/*
 * OH_ImageReceiver C API test (single process, host machine):
 * covers the consumer-side lifecycle end to end — create, surface id,
 * queue size, callback, read, frame, release, destroy — plus error
 * paths and a full producer→consumer data flow through the underlying
 * surface_lite attach mechanism.
 */

#include <pthread.h>
#include <cstdio>
#include <cstdlib>
#include <unistd.h>

#include "buffer_common.h"
#include "gfx_utils/image_receiver.h"
#include "iproducer_listener.h"
#include "securec.h"
#include "surface.h"
#include "surface_buffer.h"
#include "surface_utils.h"

namespace OHOS {
namespace {

class EmptyProducerListener : public IProducerListener {
public:
    void OnBufferReleased(SurfaceBuffer* buffer) override
    {
        (void)buffer;
    }

    void OnConsumerSurfaceDestroyed() override
    {
    }
};

constexpr uint32_t FRAME_WIDTH = 320;
constexpr uint32_t FRAME_HEIGHT = 240;
constexpr uint32_t Y_SIZE = FRAME_WIDTH * FRAME_HEIGHT;
constexpr uint32_t UV_SIZE = FRAME_WIDTH * FRAME_HEIGHT / 2;
constexpr int QUEUE_DEPTH = 3;

int g_pass = 0;
int g_fail = 0;

#define TEST_LOG(fmt, args...) printf(fmt "\n", ##args)

void Check(bool cond, const char* msg)
{
    if (cond) {
        g_pass++;
    } else {
        g_fail++;
        TEST_LOG("[FAIL] %s", msg);
    }
}

void OnFrameAvailable(OH_ImageReceiver* receiver, void* context)
{
    (void)context;
    Check(receiver != nullptr, "IR001: callback receiver not null");
}

void TestCreateDestroy(void)
{
    OH_ImageReceiver* r = OH_ImageReceiver_Create();
    Check(r != nullptr, "IR001: create receiver");
    OH_ImageReceiver_Destroy(r);
}

void TestGetSurfaceId(void)
{
    OH_ImageReceiver* r = OH_ImageReceiver_Create();
    Check(r != nullptr, "IR002: create receiver");
    uint64_t id = OH_ImageReceiver_GetSurfaceId(r);
    Check(id != 0, "IR002: surface id not zero");
    Check(OH_ImageReceiver_GetSurfaceId(nullptr) == 0, "IR002: null receiver returns 0");
    OH_ImageReceiver_Destroy(r);
}

void TestSetQueueSize(void)
{
    OH_ImageReceiver* r = OH_ImageReceiver_Create();
    Check(r != nullptr, "IR003: create receiver");
    // 3: ring depth for the NV12 flow test
    OH_ImageReceiver_SetQueueSize(r, 3);
    OH_ImageReceiver_SetQueueSize(nullptr, 3); // 3: null should not crash
    OH_ImageReceiver_Destroy(r);
}

void TestNullParams(void)
{
    OH_ImageReceiver* r = OH_ImageReceiver_Create();
    Check(r != nullptr, "IR004: create");

    OH_ImageReceiver_Buffer* buf = nullptr;
    Check(OH_ImageReceiver_ReadBuffer(nullptr, &buf) == OH_IMAGE_RECEIVER_INVALID_PARAM,
        "IR004: read null receiver");
    Check(OH_ImageReceiver_ReadBuffer(nullptr, nullptr) == OH_IMAGE_RECEIVER_INVALID_PARAM,
        "IR004: read null both");

    const GraphicFrame* frame = nullptr;
    Check(OH_ImageReceiver_GetFrame(nullptr, nullptr, &frame) == OH_IMAGE_RECEIVER_INVALID_PARAM,
        "IR004: get frame null receiver");
    Check(OH_ImageReceiver_ReleaseBuffer(nullptr, nullptr) == OH_IMAGE_RECEIVER_INVALID_PARAM,
        "IR004: release null both");
    OH_ImageReceiver_Destroy(nullptr);
    OH_ImageReceiver_Destroy(r);
}

void TestEmptyQueue(void)
{
    OH_ImageReceiver* r = OH_ImageReceiver_Create();
    Check(r != nullptr, "IR005: create receiver");
    OH_ImageReceiver_Buffer* buf = nullptr;
    Check(OH_ImageReceiver_ReadBuffer(r, &buf) == OH_IMAGE_RECEIVER_NO_BUFFER,
        "IR005: read from empty queue");
    Check(buf == nullptr, "IR005: buffer is null on empty queue");
    OH_ImageReceiver_Destroy(r);
}

void TestDoubleRelease(void)
{
    OH_ImageReceiver* r = OH_ImageReceiver_Create();
    Check(r != nullptr, "IR006: create receiver");
    OH_ImageReceiver_Buffer* buf = nullptr;
    // Reading from an empty queue gives a NULL handle
    Check(OH_ImageReceiver_ReadBuffer(r, &buf) == OH_IMAGE_RECEIVER_NO_BUFFER,
        "IR006: empty queue");
    // Releasing a NULL handle returns INVALID_PARAM (not BUFFER_NOT_VALID, because
    // we never had a valid one in the first place)
    Check(OH_ImageReceiver_ReleaseBuffer(r, buf) == OH_IMAGE_RECEIVER_INVALID_PARAM,
        "IR006: release null buffer");
    OH_ImageReceiver_Destroy(r);
}

void TestCallbackRegistration(void)
{
    OH_ImageReceiver* r = OH_ImageReceiver_Create();
    Check(r != nullptr, "IR007: create receiver");

    OH_ImageReceiver_OnBufferAvailable saved = nullptr;
    void* savedCtx = nullptr;

    // Register with a real callback and context
    OH_ImageReceiver_RegisterCallback(r, OnFrameAvailable, r);

    // Re-register with NULL cancels — no crash
    OH_ImageReceiver_RegisterCallback(r, nullptr, nullptr);

    // Register again to restore
    OH_ImageReceiver_RegisterCallback(r, OnFrameAvailable, r);

    OH_ImageReceiver_Destroy(r);
}

SurfaceBuffer** AttachTestFrames(Surface* producer, int count)
{
    if (producer == nullptr || count <= 0) {
        return nullptr;
    }
    auto** wrappers = new SurfaceBuffer* [count]; // count: number of frames to attach
    for (int i = 0; i < count; i++) { // count: loop all frames
        wrappers[i] = SurfaceBuffer::CreateSurfaceBuffer(nullptr);
        Check(wrappers[i] != nullptr, "IR008: create wrapper");
        GraphicFrame gf;
        if (memset_s(&gf, sizeof(gf), 0, sizeof(gf)) != EOK) {
            Check(false, "IR008: memset_s failed");
            delete[] wrappers;
            return nullptr;
        }
        gf.format = GRAPHIC_FRAME_FORMAT_NV12;
        gf.width = FRAME_WIDTH;
        gf.height = FRAME_HEIGHT;
        gf.chunkCount = 2; // 2: Y plane + UV plane
        gf.chunks[0].virAddr = nullptr;
        gf.chunks[0].size = Y_SIZE;
        gf.chunks[1].size = UV_SIZE;
        gf.drvHandle = i;
        wrappers[i]->SetFrame(gf);
        Check(producer->AttachBuffer(wrappers[i], true) == SURFACE_ERROR_OK, "IR008: attach");
    }
    return wrappers;
}

void DrainAndVerify(OH_ImageReceiver* receiver, int count)
{
    if (receiver == nullptr || count <= 0) {
        return;
    }
    for (int frame = 0; frame < count; frame++) { // count: drain all frames
        OH_ImageReceiver_Buffer* buf = nullptr;
        int32_t ret = OH_ImageReceiver_ReadBuffer(receiver, &buf);
        Check(ret == OH_IMAGE_RECEIVER_OK, "IR008: read buffer");
        Check(buf != nullptr, "IR008: buffer handle");
        if (buf == nullptr) {
            continue;
        }
        const GraphicFrame* gf = nullptr;
        ret = OH_ImageReceiver_GetFrame(receiver, buf, &gf);
        Check(ret == OH_IMAGE_RECEIVER_OK, "IR008: get frame");
        if (gf != nullptr) {
            Check(gf->chunkCount == 2, "IR008: NV12 chunk count"); // 2: Y + UV
            Check(gf->chunks[0].size == Y_SIZE, "IR008: Y size");
            Check(gf->chunks[1].size == UV_SIZE, "IR008: UV size");
        }
        ret = OH_ImageReceiver_ReleaseBuffer(receiver, buf);
        Check(ret == OH_IMAGE_RECEIVER_OK, "IR008: release buffer");
    }
}

void TestFullFlow(void)
{
    OH_ImageReceiver* receiver = OH_ImageReceiver_Create();
    Check(receiver != nullptr, "IR008: create receiver");
    OH_ImageReceiver_SetQueueSize(receiver, QUEUE_DEPTH);
    uint64_t surfaceId = OH_ImageReceiver_GetSurfaceId(receiver);
    Check(surfaceId != 0, "IR008: surface id");

    Surface* producer = Surface::CreateSurfaceAsProducer(surfaceId);
    Check(producer != nullptr, "IR008: create producer");
    auto* producerListener = new EmptyProducerListener();
    producer->RegisterProducerListener(*producerListener);

    SurfaceBuffer** wrappers = AttachTestFrames(producer, QUEUE_DEPTH);
    DrainAndVerify(receiver, QUEUE_DEPTH);

    // Queue is drained: reading again returns NO_BUFFER.
    OH_ImageReceiver_Buffer* empty = nullptr;
    Check(OH_ImageReceiver_ReadBuffer(receiver, &empty) == OH_IMAGE_RECEIVER_NO_BUFFER,
        "IR008: drained queue returns NO_BUFFER");

    // Register callback, re-attach one wrapper to trigger the callback path.
    OH_ImageReceiver_RegisterCallback(receiver, OnFrameAvailable, receiver);
    GraphicFrame gf;
    if (memset_s(&gf, sizeof(gf), 0, sizeof(gf)) != EOK) {
        Check(false, "IR008: memset_s failed");
        delete[] wrappers;
        delete producerListener;
        delete producer;
        OH_ImageReceiver_Destroy(receiver);
        return;
    }
    gf.format = GRAPHIC_FRAME_FORMAT_NONE;
    gf.chunkCount = 1; // 1: single-segment probe frame
    gf.chunks[0].size = 64; // 64: probe frame size (bytes)
    gf.drvHandle = QUEUE_DEPTH;
    wrappers[0]->SetFrame(gf);
    producer->AttachBuffer(wrappers[0], true);
    OH_ImageReceiver_Buffer* cbBuf = nullptr;
    Check(OH_ImageReceiver_ReadBuffer(receiver, &cbBuf) == OH_IMAGE_RECEIVER_OK,
        "IR008: read after callback attach");
    if (cbBuf != nullptr) {
        OH_ImageReceiver_ReleaseBuffer(receiver, cbBuf);
    }

    for (int i = 0; i < QUEUE_DEPTH; i++) {
        SurfaceBuffer::DestroySurfaceBuffer(wrappers[i]);
    }
    delete[] wrappers;
    // Destroy order: receiver (queue) → producer (proxy) → listener.
    OH_ImageReceiver_Destroy(receiver);
    delete producer;
    delete producerListener;
}

int Run(void)
{
    TestCreateDestroy();
    TestGetSurfaceId();
    TestSetQueueSize();
    TestNullParams();
    TestEmptyQueue();
    TestDoubleRelease();
    TestCallbackRegistration();
    TestFullFlow();
    TEST_LOG("==== image_receiver test: %d passed, %d failed ====", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}

} // namespace
} // namespace OHOS

int main()
{
    return OHOS::Run();
}
