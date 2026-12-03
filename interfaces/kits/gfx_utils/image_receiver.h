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

/**
 * @addtogroup ImageReceiver
 * @{
 *
 * @brief Provides C interfaces for consuming multi-segment frame data.
 *
 * @since 26.1.0
 */

/**
 * @file image_receiver.h
 *
 * @brief C API for the image receiver.
 *
 * @library libimage_receiver.so
 * @since 26.1.0
 */

#ifndef IMAGE_RECEIVER_H
#define IMAGE_RECEIVER_H

#include <stdint.h>
#include "graphic_frame.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Opaque image receiver handle.
 *
 * @since 26.1.0
 */
typedef struct OH_ImageReceiver OH_ImageReceiver;

/**
 * @brief Opaque image buffer handle.
 *
 * Valid between OH_ImageReceiver_ReadBuffer and
 * OH_ImageReceiver_ReleaseBuffer.
 *
 * @since 26.1.0
 */
typedef struct OH_ImageReceiver_Buffer OH_ImageReceiver_Buffer;

/**
 * @brief Callback invoked when a new buffer becomes available.
 *
 * Do not perform time-consuming operations in the callback.
 *
 * @param receiver Indicates the receiver that has a new buffer.
 * @param context Indicates the user context passed at registration.
 * @since 26.1.0
 */
typedef void (*OH_ImageReceiver_OnBufferAvailable)(OH_ImageReceiver* receiver, void* context);

/**
 * @brief Enumerates the return values of the image receiver API.
 *
 * @since 26.1.0
 */
typedef enum {
    /** Operation succeeded. */
    OH_IMAGE_RECEIVER_OK = 0,
    /** Parameter is NULL or invalid. */
    OH_IMAGE_RECEIVER_INVALID_PARAM = -1,
    /** Queue is empty, no buffer to read. */
    OH_IMAGE_RECEIVER_NO_BUFFER = -2,
    /** Buffer handle is invalid. */
    OH_IMAGE_RECEIVER_BUFFER_NOT_VALID = -3,
} OH_ImageReceiver_ErrorCode;

/**
 * @brief Creates an image receiver.
 *
 * @return Returns the receiver handle; returns NULL on failure.
 * @release OH_ImageReceiver_Destroy {return}
 * @since 26.1.0
 */
OH_ImageReceiver* OH_ImageReceiver_Create(void);

/**
 * @brief Obtains the global surface id of the receiver.
 *
 * The producer uses this id to attach buffers.
 *
 * @param receiver Indicates the receiver handle.
 * @return Returns the surface id; returns 0 on failure.
 * @since 26.1.0
 */
uint64_t OH_ImageReceiver_GetSurfaceId(OH_ImageReceiver* receiver);

/**
 * @brief Sets the frame queue depth.
 *
 * Should be called before the producer starts attaching buffers.
 * Default is 1, valid range is [1, 10].
 *
 * @param receiver Indicates the receiver handle.
 * @param queueSize Indicates the maximum number of queued frames.
 * @since 26.1.0
 */
void OH_ImageReceiver_SetQueueSize(OH_ImageReceiver* receiver, uint8_t queueSize);

/**
 * @brief Registers a callback invoked when a buffer becomes available.
 *
 * Re-registering replaces the previous callback. Passing NULL cancels.
 *
 * @param receiver Indicates the receiver handle.
 * @param callback Indicates the callback function; NULL to cancel.
 * @param context Indicates the user context passed to the callback.
 * @since 26.1.0
 */
void OH_ImageReceiver_RegisterCallback(OH_ImageReceiver* receiver,
    OH_ImageReceiver_OnBufferAvailable callback, void* context);

/**
 * @brief Reads a buffer from the queue.
 *
 * The returned buffer handle is valid until the matching
 * OH_ImageReceiver_ReleaseBuffer call.
 *
 * @param receiver Indicates the receiver handle.
 * @param buffer Output: the buffer handle, set to NULL on failure.
 * @return Returns OH_IMAGE_RECEIVER_OK on success;
 *         OH_IMAGE_RECEIVER_NO_BUFFER if the queue is empty;
 *         OH_IMAGE_RECEIVER_INVALID_PARAM if receiver or buffer is NULL.
 * @since 26.1.0
 */
int32_t OH_ImageReceiver_ReadBuffer(OH_ImageReceiver* receiver, OH_ImageReceiver_Buffer** buffer);

/**
 * @brief Obtains the frame description of a buffer.
 *
 * Returns a read-only GraphicFrame view. The view is valid until
 * OH_ImageReceiver_ReleaseBuffer.
 *
 * @param receiver Indicates the receiver handle.
 * @param buffer Indicates the buffer handle obtained from ReadBuffer.
 * @param frame Output: the frame description pointer.
 * @return Returns OH_IMAGE_RECEIVER_OK on success; error code otherwise.
 * @since 26.1.0
 */
int32_t OH_ImageReceiver_GetFrame(OH_ImageReceiver* receiver, OH_ImageReceiver_Buffer* buffer,
    const GraphicFrame** frame);

/**
 * @brief Releases a consumed buffer.
 *
 * @param receiver Indicates the receiver handle.
 * @param buffer Indicates the buffer handle to release.
 * @return Returns OH_IMAGE_RECEIVER_OK on success; error code otherwise.
 * @since 26.1.0
 */
int32_t OH_ImageReceiver_ReleaseBuffer(OH_ImageReceiver* receiver, OH_ImageReceiver_Buffer* buffer);

/**
 * @brief Destroys the receiver.
 *
 * After this call the handle is invalid.
 *
 * @param receiver Indicates the receiver handle.
 * @since 26.1.0
 */
void OH_ImageReceiver_Destroy(OH_ImageReceiver* receiver);

#ifdef __cplusplus
}
#endif

#endif /* IMAGE_RECEIVER_H */
