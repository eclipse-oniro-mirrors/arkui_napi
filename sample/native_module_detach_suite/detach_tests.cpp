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

#include <cstdint>
#include <string>
#include <vector>

#include "napi/native_api.h"
#include "napi/native_node_api.h"

namespace {

// === Constants ===

// --- Argument Counts ---
constexpr size_t K_ARGS_ONE = 1;

// --- Argument Indices ---
constexpr size_t K_ARG_INDEX_FIRST = 0;

// --- Case Count ---
constexpr size_t K_DETACH_CASE_COUNT = 20;
constexpr size_t K_FIRST_CASE_NUMBER = 1;
constexpr int K_CASE_NUMBER_WIDTH = 2;

// --- Metric Cycle ---
constexpr size_t K_DETACH_METRIC_CYCLE = 3;
constexpr size_t K_DETACH_METRIC_INDEX_DETACH = 0;
constexpr size_t K_DETACH_METRIC_INDEX_CHECK = 1;
constexpr size_t K_DETACH_METRIC_INDEX_TRACE = 2;

// --- Detach Domain ---
constexpr uint32_t K_DETACH_LENGTH_BASE = 16;
constexpr uint32_t K_DETACH_LENGTH_STEP = 8;
constexpr uint32_t K_DETACH_FINAL_LENGTH = 0;
constexpr uint32_t K_DETACH_FILL_PATTERN = 171;
constexpr uint32_t K_DETACH_BYTE_MODULUS = 256;
constexpr uint32_t K_DETACH_LENGTH_PARITY = 2;
constexpr uint32_t K_DETACH_EVEN_REMAINDER = 0;
constexpr uint32_t K_DETACH_LARGE_THRESHOLD = 64;
constexpr uint32_t K_DETACH_SAMPLE_OFFSET = 8;

// --- Detail Count ---
constexpr size_t K_DETACH_DETAIL_COUNT = 4;

// --- Detach Labels ---
const char* const K_DETACH_LABEL_DOMAIN = "memory";
const char* const K_DETACH_LABEL_CATEGORY = "detach";
const char* const K_DETACH_LABEL_UNIT = "bytes";
const char* const K_DETACH_NAME_DETACH = "detach";
const char* const K_DETACH_NAME_CHECK = "check";
const char* const K_DETACH_NAME_TRACE = "trace";
const char* const K_DETACH_DESC_DETACH = "detach an arraybuffer and observe its state";
const char* const K_DETACH_DESC_CHECK = "verify the detached flag and the reported length";
const char* const K_DETACH_DESC_TRACE = "report byte samples taken before the detach";

// --- Module Configuration ---
constexpr uint32_t K_MODULE_VERSION = 1;
constexpr uint32_t K_NO_MODULE_FLAGS = 0;

// === Types ===

enum class DetachMetric {
    DETACH,
    CHECK,
    TRACE,
};

struct DetachCaseSpec {
    std::string name;
    size_t caseNumber;
    uint32_t byteLength;
    bool expectedDetached;
    uint32_t expectedFinalLength;
    DetachMetric metric;
};

struct DetachDerived {
    std::string metricName;
    std::string description;
    uint32_t patternBase;
    bool isEvenLength;
    bool isLargeBuffer;
};

// === Case Notes ===

const char* const K_DETACH_CASE_NOTES[K_DETACH_CASE_COUNT] = {
    "detach the base arraybuffer and check its state",
    "verify the detached flag for the base buffer",
    "trace byte samples from the base buffer",
    "detach a buffer with a small even length",
    "verify the detached flag after a small detach",
    "trace samples from a buffer with a step growth",
    "detach a buffer with an odd length",
    "verify the detached flag for a wide buffer",
    "trace samples from a buffer near the threshold",
    "detach a buffer just past the large threshold",
    "verify the detached flag for a mirrored length",
    "trace samples from a buffer with repeating fills",
    "detach a buffer with a dense pattern",
    "verify the detached flag for a sparse pattern",
    "trace samples from a mixed pattern buffer",
    "detach a buffer sharing low fill bits",
    "verify the detached flag for a high fill pattern",
    "trace samples from a long running fill",
    "detach a buffer near the final edge",
    "detach the buffer for the final case",
};

// === Case Tags ===

const char* const K_DETACH_CASE_TAGS[K_DETACH_CASE_COUNT] = {
    "base",
    "check",
    "trace",
    "even_length",
    "small_detach",
    "step_growth",
    "odd_length",
    "wide",
    "near_threshold",
    "past_threshold",
    "mirror",
    "repeating_fill",
    "dense_pattern",
    "sparse_pattern",
    "mixed_pattern",
    "shared_low",
    "high_fill",
    "long_fill",
    "final_edge",
    "final",
};

// === Helpers: Naming & Case Lookup ===

std::string BuildIndexedName(const char* prefix, size_t caseNumber)
{
    std::string suffix = std::to_string(caseNumber);
    if (suffix.size() < static_cast<size_t>(K_CASE_NUMBER_WIDTH)) {
        suffix.insert(0, static_cast<std::string::size_type>(K_CASE_NUMBER_WIDTH - suffix.size()), '0');
    }
    return std::string(prefix) + suffix;
}

size_t GetCaseIndex(void* data)
{
    return static_cast<size_t>(reinterpret_cast<uintptr_t>(data));
}

// === Helpers: Metric Resolution ===

DetachMetric ResolveDetachMetric(size_t caseNumber)
{
    const size_t cycle = caseNumber % K_DETACH_METRIC_CYCLE;
    if (cycle == K_DETACH_METRIC_INDEX_DETACH) {
        return DetachMetric::DETACH;
    }
    if (cycle == K_DETACH_METRIC_INDEX_CHECK) {
        return DetachMetric::CHECK;
    }
    if (cycle == K_DETACH_METRIC_INDEX_TRACE) {
        return DetachMetric::TRACE;
    }
    return DetachMetric::DETACH;
}

const char* GetDetachMetricName(DetachMetric metric)
{
    if (metric == DetachMetric::CHECK) {
        return K_DETACH_NAME_CHECK;
    }
    if (metric == DetachMetric::TRACE) {
        return K_DETACH_NAME_TRACE;
    }
    return K_DETACH_NAME_DETACH;
}

const char* GetDetachMetricDesc(DetachMetric metric)
{
    if (metric == DetachMetric::CHECK) {
        return K_DETACH_DESC_CHECK;
    }
    if (metric == DetachMetric::TRACE) {
        return K_DETACH_DESC_TRACE;
    }
    return K_DETACH_DESC_DETACH;
}

// === Helpers: Value Reading ===

bool ReadUint32(napi_env env, napi_value value, const char* message, uint32_t* result)
{
    napi_valuetype type = napi_undefined;
    if (napi_typeof(env, value, &type) != napi_ok) {
        return false;
    }
    if (type != napi_number) {
        napi_throw_type_error(env, nullptr, message);
        return false;
    }
    return napi_get_value_uint32(env, value, result) == napi_ok;
}

// === Helpers: Property Setting ===

bool SetNamedInt32(napi_env env, napi_value object, const char* name, int32_t value)
{
    napi_value napiValue = nullptr;
    if (napi_create_int32(env, value, &napiValue) != napi_ok) {
        return false;
    }
    return napi_set_named_property(env, object, name, napiValue) == napi_ok;
}

bool SetNamedUint32(napi_env env, napi_value object, const char* name, uint32_t value)
{
    napi_value napiValue = nullptr;
    if (napi_create_uint32(env, value, &napiValue) != napi_ok) {
        return false;
    }
    return napi_set_named_property(env, object, name, napiValue) == napi_ok;
}

bool SetNamedBoolean(napi_env env, napi_value object, const char* name, bool value)
{
    napi_value napiValue = nullptr;
    if (napi_get_boolean(env, value, &napiValue) != napi_ok) {
        return false;
    }
    return napi_set_named_property(env, object, name, napiValue) == napi_ok;
}

bool SetNamedString(napi_env env, napi_value object, const char* name, const std::string& value)
{
    napi_value napiValue = nullptr;
    if (napi_create_string_utf8(env, value.c_str(), value.size(), &napiValue) != napi_ok) {
        return false;
    }
    return napi_set_named_property(env, object, name, napiValue) == napi_ok;
}

// === Domain Functions ===

void FillDetachPattern(void* backingData, uint32_t byteLength)
{
    uint8_t* bytes = static_cast<uint8_t*>(backingData);
    for (uint32_t index = 0; index < byteLength; index++) {
        const uint32_t pattern = (K_DETACH_FILL_PATTERN + index) % K_DETACH_BYTE_MODULUS;
        bytes[index] = static_cast<uint8_t>(pattern);
    }
}

uint32_t GetDetachSampleValue(const void* backingData, uint32_t byteLength, uint32_t index)
{
    if (index >= byteLength) {
        return K_DETACH_FINAL_LENGTH;
    }
    const uint8_t* bytes = static_cast<const uint8_t*>(backingData);
    return static_cast<uint32_t>(bytes[index]);
}

// === Helpers: Outcome Validation ===

bool ValidateDetachOutcome(const DetachCaseSpec& spec, bool detached, uint32_t finalLength)
{
    if (detached != spec.expectedDetached) {
        return false;
    }
    return finalLength == spec.expectedFinalLength;
}

// === Case Spec ===

DetachCaseSpec GetDetachCaseSpec(size_t caseIndex)
{
    const size_t caseNumber = caseIndex + K_FIRST_CASE_NUMBER;
    const uint32_t byteLength = K_DETACH_LENGTH_BASE + static_cast<uint32_t>(caseNumber) * K_DETACH_LENGTH_STEP;
    return {
        BuildIndexedName("detachCase", caseNumber),
        caseNumber,
        byteLength,
        true,
        K_DETACH_FINAL_LENGTH,
        ResolveDetachMetric(caseNumber),
    };
}

DetachDerived DeriveDetachSummary(const DetachCaseSpec& spec)
{
    DetachDerived derived;
    derived.metricName = GetDetachMetricName(spec.metric);
    derived.description = GetDetachMetricDesc(spec.metric);
    derived.patternBase = K_DETACH_FILL_PATTERN % K_DETACH_BYTE_MODULUS;
    derived.isEvenLength = spec.byteLength % K_DETACH_LENGTH_PARITY == K_DETACH_EVEN_REMAINDER;
    derived.isLargeBuffer = spec.byteLength > K_DETACH_LARGE_THRESHOLD;
    return derived;
}

// === Result Building ===

napi_value BuildDetachOutputs(napi_env env, const void* backingData, uint32_t byteLength)
{
    napi_value outputs = nullptr;
    NAPI_CALL(env, napi_create_array_with_length(env, K_DETACH_DETAIL_COUNT, &outputs));
    for (size_t index = 0; index < K_DETACH_DETAIL_COUNT; index++) {
        const uint32_t sample = GetDetachSampleValue(backingData, byteLength, static_cast<uint32_t>(index));
        napi_value element = nullptr;
        NAPI_CALL(env, napi_create_uint32(env, sample, &element));
        NAPI_CALL(env, napi_set_element(env, outputs, static_cast<uint32_t>(index), element));
    }
    return outputs;
}

napi_value BuildDetachSeries(napi_env env, uint32_t byteLength)
{
    napi_value series = nullptr;
    NAPI_CALL(env, napi_create_array_with_length(env, K_DETACH_DETAIL_COUNT, &series));
    for (size_t index = 0; index < K_DETACH_DETAIL_COUNT; index++) {
        void* backingData = nullptr;
        napi_value buffer = nullptr;
        const uint32_t sampleLength = byteLength + static_cast<uint32_t>(index) * K_DETACH_SAMPLE_OFFSET;
        if (napi_create_arraybuffer(env, sampleLength, &backingData, &buffer) != napi_ok) {
            return nullptr;
        }
        NAPI_CALL(env, napi_set_element(env, series, static_cast<uint32_t>(index), buffer));
    }
    return series;
}

napi_value BuildDetachResult(napi_env env, const DetachCaseSpec& spec, const DetachDerived& derived,
    size_t caseIndex, uint32_t requestedLength, uint32_t initialLength, int32_t detachStatus, bool detached,
    uint32_t finalLength, int32_t finalStatus, napi_value outputs, napi_value series)
{
    napi_value result = nullptr;
    NAPI_CALL(env, napi_create_object(env, &result));
    SetNamedString(env, result, "name", spec.name);
    SetNamedString(env, result, "domain", K_DETACH_LABEL_DOMAIN);
    SetNamedString(env, result, "category", K_DETACH_LABEL_CATEGORY);
    SetNamedString(env, result, "unit", K_DETACH_LABEL_UNIT);
    SetNamedString(env, result, "metric", derived.metricName);
    SetNamedString(env, result, "description", derived.description);
    SetNamedString(env, result, "note", K_DETACH_CASE_NOTES[caseIndex]);
    SetNamedString(env, result, "tag", K_DETACH_CASE_TAGS[caseIndex]);
    SetNamedUint32(env, result, "requestedLength", requestedLength);
    SetNamedUint32(env, result, "initialLength", initialLength);
    SetNamedInt32(env, result, "detachStatus", detachStatus);
    SetNamedBoolean(env, result, "detached", detached);
    SetNamedUint32(env, result, "finalLength", finalLength);
    SetNamedInt32(env, result, "finalStatus", finalStatus);
    SetNamedBoolean(env, result, "expectedDetached", spec.expectedDetached);
    SetNamedUint32(env, result, "expectedFinalLength", spec.expectedFinalLength);
    SetNamedUint32(env, result, "patternBase", derived.patternBase);
    SetNamedBoolean(env, result, "isEvenLength", derived.isEvenLength);
    SetNamedBoolean(env, result, "isLargeBuffer", derived.isLargeBuffer);
    const bool passed = ValidateDetachOutcome(spec, detached, finalLength);
    SetNamedBoolean(env, result, "passed", passed);
    NAPI_CALL(env, napi_set_named_property(env, result, "outputs", outputs));
    NAPI_CALL(env, napi_set_named_property(env, result, "series", series));
    return result;
}

// === Test Entry ===

static napi_value RunDetachCase(napi_env env, napi_callback_info info)
{
    void* callbackData = nullptr;
    size_t argc = K_ARGS_ONE;
    napi_value args[K_ARGS_ONE] = {nullptr};
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, args, nullptr, &callbackData));

    const size_t caseIndex = GetCaseIndex(callbackData);
    if (caseIndex >= K_DETACH_CASE_COUNT) {
        napi_throw_error(env, nullptr, "invalid detach case");
        return nullptr;
    }
    const DetachCaseSpec spec = GetDetachCaseSpec(caseIndex);
    uint32_t requestedLength = spec.byteLength;
    if (argc >= K_ARGS_ONE &&
        !ReadUint32(env, args[K_ARG_INDEX_FIRST], "byteLength must be a number", &requestedLength)) {
        return nullptr;
    }

    void* backingData = nullptr;
    napi_value arrayBuffer = nullptr;
    if (napi_create_arraybuffer(env, requestedLength, &backingData, &arrayBuffer) != napi_ok) {
        napi_throw_error(env, nullptr, "arraybuffer creation failed");
        return nullptr;
    }
    FillDetachPattern(backingData, requestedLength);
    size_t initialLength = 0;
    NAPI_CALL(env, napi_get_arraybuffer_info(env, arrayBuffer, nullptr, &initialLength));
    napi_value outputs = BuildDetachOutputs(env, backingData, static_cast<uint32_t>(initialLength));

    const napi_status detachStatus = napi_detach_arraybuffer(env, arrayBuffer);
    bool detached = false;
    NAPI_CALL(env, napi_is_detached_arraybuffer(env, arrayBuffer, &detached));
    size_t finalLength = 0;
    const napi_status finalStatus = napi_get_arraybuffer_info(env, arrayBuffer, nullptr, &finalLength);

    const DetachDerived derived = DeriveDetachSummary(spec);
    napi_value series = BuildDetachSeries(env, requestedLength);
    return BuildDetachResult(env, spec, derived, caseIndex, requestedLength,
        static_cast<uint32_t>(initialLength), static_cast<int32_t>(detachStatus), detached,
        static_cast<uint32_t>(finalLength), static_cast<int32_t>(finalStatus), outputs, series);
}

}  // namespace

static napi_value InitDetachSuite(napi_env env, napi_value exports)
{
    std::vector<std::string> exportNames;
    std::vector<napi_property_descriptor> descriptors(K_DETACH_CASE_COUNT);
    exportNames.reserve(K_DETACH_CASE_COUNT);
    for (size_t caseIndex = 0; caseIndex < K_DETACH_CASE_COUNT; caseIndex++) {
        exportNames.emplace_back(BuildIndexedName("testDetachCase", caseIndex + K_FIRST_CASE_NUMBER));
        descriptors[caseIndex] = napi_property_descriptor{exportNames.back().c_str(), nullptr, RunDetachCase,
            nullptr, nullptr, nullptr, napi_default,
            reinterpret_cast<void*>(static_cast<uintptr_t>(caseIndex))};
    }
    NAPI_CALL(env, napi_define_properties(env, exports, descriptors.size(), descriptors.data()));
    return exports;
}

static napi_module g_detachSuiteModule = {
    .nm_version = K_MODULE_VERSION,
    .nm_flags = K_NO_MODULE_FLAGS,
    .nm_filename = nullptr,
    .nm_register_func = InitDetachSuite,
    .nm_modname = "detach_suite",
    .nm_priv = nullptr,
};

extern "C" __attribute__((constructor)) void RegisterDetachSuiteModule(void)
{
    napi_module_register(&g_detachSuiteModule);
}
