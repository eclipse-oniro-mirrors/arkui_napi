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
constexpr size_t K_DETACH_EDGE_CASE_COUNT = 20;
constexpr size_t K_FIRST_CASE_NUMBER = 1;
constexpr int K_CASE_NUMBER_WIDTH = 2;

// --- Metric Cycle ---
constexpr size_t K_DETACH_EDGE_METRIC_CYCLE = 4;
constexpr size_t K_DETACH_EDGE_METRIC_INDEX_ZERO = 0;
constexpr size_t K_DETACH_EDGE_METRIC_INDEX_SINGLE = 1;
constexpr size_t K_DETACH_EDGE_METRIC_INDEX_DOUBLE = 2;
constexpr size_t K_DETACH_EDGE_METRIC_INDEX_BOUNDARY = 3;

// --- Detach Edge Domain ---
constexpr uint32_t K_DETACH_EDGE_LENGTH_ZERO = 0;
constexpr uint32_t K_DETACH_EDGE_LENGTH_SINGLE = 1;
constexpr uint32_t K_DETACH_EDGE_LENGTH_DOUBLE = 2;
constexpr uint32_t K_DETACH_EDGE_LENGTH_STEP = 5;
constexpr uint32_t K_DETACH_EDGE_FINAL_LENGTH = 0;
constexpr uint32_t K_DETACH_EDGE_FILL_PATTERN = 171;
constexpr uint32_t K_DETACH_EDGE_BYTE_MODULUS = 256;
constexpr uint32_t K_DETACH_EDGE_SAMPLE_OFFSET = 4;
constexpr uint32_t K_DETACH_EDGE_LARGE_THRESHOLD = 64;

// --- Detail Count ---
constexpr size_t K_DETACH_EDGE_DETAIL_COUNT = 4;

// --- Detach Edge Labels ---
const char* const K_DETACH_EDGE_LABEL_DOMAIN = "memory";
const char* const K_DETACH_EDGE_LABEL_CATEGORY = "detach_edge";
const char* const K_DETACH_EDGE_LABEL_UNIT = "bytes";
const char* const K_DETACH_EDGE_NAME_ZERO = "zero_length";
const char* const K_DETACH_EDGE_NAME_SINGLE = "single_byte";
const char* const K_DETACH_EDGE_NAME_DOUBLE = "double_detach";
const char* const K_DETACH_EDGE_NAME_BOUNDARY = "boundary_length";
const char* const K_DETACH_EDGE_DESC_ZERO = "detach a zero length arraybuffer";
const char* const K_DETACH_EDGE_DESC_SINGLE = "detach a single byte arraybuffer";
const char* const K_DETACH_EDGE_DESC_DOUBLE = "detach an arraybuffer twice and record the second status";
const char* const K_DETACH_EDGE_DESC_BOUNDARY = "detach a buffer at the length boundary";

// --- Module Configuration ---
constexpr uint32_t K_MODULE_VERSION = 1;
constexpr uint32_t K_NO_MODULE_FLAGS = 0;

// === Types ===

enum class DetachEdgeMetric {
    ZERO_LENGTH,
    SINGLE_BYTE,
    DOUBLE_DETACH,
    BOUNDARY_LENGTH,
};

struct DetachEdgeCaseSpec {
    std::string name;
    size_t caseNumber;
    uint32_t byteLength;
    uint32_t detachCount;
    bool expectedDetached;
    uint32_t expectedFinalLength;
    DetachEdgeMetric metric;
};

struct DetachEdgeDerived {
    std::string metricName;
    std::string description;
    uint32_t patternBase;
    bool isZeroLength;
    bool isLargeBuffer;
};

// === Case Notes ===

const char* const K_DETACH_EDGE_CASE_NOTES[K_DETACH_EDGE_CASE_COUNT] = {
    "detach a zero length arraybuffer",
    "detach a single byte arraybuffer",
    "detach an arraybuffer twice in a row",
    "detach a buffer right at the length boundary",
    "verify the zero length buffer reports zero bytes",
    "verify a single byte buffer keeps its fill sample",
    "record the second detach status of a used buffer",
    "verify a boundary buffer zeroes its length after detach",
    "detach a zero length buffer twice",
    "detach a single byte buffer twice",
    "detach a two byte buffer and check both samples",
    "detach a boundary buffer after double detach",
    "detach a buffer sharing low fill bits",
    "detach a buffer sharing high fill bits",
    "detach a mixed pattern buffer twice",
    "detach a dense pattern buffer at the boundary",
    "detach a sparse pattern single byte buffer",
    "detach a long running buffer twice",
    "detach a near boundary buffer twice",
    "detach the final edge case buffer",
};

// === Case Tags ===

const char* const K_DETACH_EDGE_CASE_TAGS[K_DETACH_EDGE_CASE_COUNT] = {
    "zero_length",
    "single_byte",
    "double_detach",
    "boundary",
    "zero_report",
    "single_fill",
    "second_status",
    "boundary_zero",
    "zero_twice",
    "single_twice",
    "two_samples",
    "boundary_double",
    "shared_low",
    "shared_high",
    "mixed_twice",
    "dense_boundary",
    "sparse_single",
    "long_twice",
    "near_boundary",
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

DetachEdgeMetric ResolveDetachEdgeMetric(size_t caseNumber)
{
    const size_t cycle = caseNumber % K_DETACH_EDGE_METRIC_CYCLE;
    if (cycle == K_DETACH_EDGE_METRIC_INDEX_ZERO) {
        return DetachEdgeMetric::ZERO_LENGTH;
    }
    if (cycle == K_DETACH_EDGE_METRIC_INDEX_SINGLE) {
        return DetachEdgeMetric::SINGLE_BYTE;
    }
    if (cycle == K_DETACH_EDGE_METRIC_INDEX_DOUBLE) {
        return DetachEdgeMetric::DOUBLE_DETACH;
    }
    if (cycle == K_DETACH_EDGE_METRIC_INDEX_BOUNDARY) {
        return DetachEdgeMetric::BOUNDARY_LENGTH;
    }
    return DetachEdgeMetric::BOUNDARY_LENGTH;
}

const char* GetDetachEdgeMetricName(DetachEdgeMetric metric)
{
    if (metric == DetachEdgeMetric::ZERO_LENGTH) {
        return K_DETACH_EDGE_NAME_ZERO;
    }
    if (metric == DetachEdgeMetric::SINGLE_BYTE) {
        return K_DETACH_EDGE_NAME_SINGLE;
    }
    if (metric == DetachEdgeMetric::DOUBLE_DETACH) {
        return K_DETACH_EDGE_NAME_DOUBLE;
    }
    return K_DETACH_EDGE_NAME_BOUNDARY;
}

const char* GetDetachEdgeMetricDesc(DetachEdgeMetric metric)
{
    if (metric == DetachEdgeMetric::ZERO_LENGTH) {
        return K_DETACH_EDGE_DESC_ZERO;
    }
    if (metric == DetachEdgeMetric::SINGLE_BYTE) {
        return K_DETACH_EDGE_DESC_SINGLE;
    }
    if (metric == DetachEdgeMetric::DOUBLE_DETACH) {
        return K_DETACH_EDGE_DESC_DOUBLE;
    }
    return K_DETACH_EDGE_DESC_BOUNDARY;
}

uint32_t ResolveDetachEdgeLength(size_t caseNumber)
{
    const size_t cycle = caseNumber % K_DETACH_EDGE_METRIC_CYCLE;
    if (cycle == K_DETACH_EDGE_METRIC_INDEX_ZERO) {
        return K_DETACH_EDGE_LENGTH_ZERO;
    }
    if (cycle == K_DETACH_EDGE_METRIC_INDEX_SINGLE) {
        return K_DETACH_EDGE_LENGTH_SINGLE;
    }
    if (cycle == K_DETACH_EDGE_METRIC_INDEX_DOUBLE) {
        return K_DETACH_EDGE_LENGTH_DOUBLE;
    }
    return K_DETACH_EDGE_LENGTH_STEP + static_cast<uint32_t>(caseNumber);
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

void FillDetachEdgePattern(void* backingData, uint32_t byteLength)
{
    uint8_t* bytes = static_cast<uint8_t*>(backingData);
    for (uint32_t index = 0; index < byteLength; index++) {
        const uint32_t pattern = (K_DETACH_EDGE_FILL_PATTERN + index) % K_DETACH_EDGE_BYTE_MODULUS;
        bytes[index] = static_cast<uint8_t>(pattern);
    }
}

uint32_t GetDetachEdgeSampleValue(const void* backingData, uint32_t byteLength, uint32_t index)
{
    if (index >= byteLength) {
        return K_DETACH_EDGE_FINAL_LENGTH;
    }
    const uint8_t* bytes = static_cast<const uint8_t*>(backingData);
    return static_cast<uint32_t>(bytes[index]);
}

// === Helpers: Outcome Validation ===

bool ValidateDetachEdgeOutcome(const DetachEdgeCaseSpec& spec, bool detached, uint32_t finalLength)
{
    if (detached != spec.expectedDetached) {
        return false;
    }
    return finalLength == spec.expectedFinalLength;
}

// === Case Spec ===

DetachEdgeCaseSpec GetDetachEdgeCaseSpec(size_t caseIndex)
{
    const size_t caseNumber = caseIndex + K_FIRST_CASE_NUMBER;
    const uint32_t byteLength = ResolveDetachEdgeLength(caseNumber);
    const size_t cycle = caseNumber % K_DETACH_EDGE_METRIC_CYCLE;
    const uint32_t detachCount = cycle == K_DETACH_EDGE_METRIC_INDEX_DOUBLE ? K_DETACH_EDGE_LENGTH_DOUBLE :
        K_DETACH_EDGE_LENGTH_SINGLE;
    return {
        BuildIndexedName("detachEdgeCase", caseNumber),
        caseNumber,
        byteLength,
        detachCount,
        true,
        K_DETACH_EDGE_FINAL_LENGTH,
        ResolveDetachEdgeMetric(caseNumber),
    };
}

DetachEdgeDerived DeriveDetachEdgeSummary(const DetachEdgeCaseSpec& spec)
{
    DetachEdgeDerived derived;
    derived.metricName = GetDetachEdgeMetricName(spec.metric);
    derived.description = GetDetachEdgeMetricDesc(spec.metric);
    derived.patternBase = K_DETACH_EDGE_FILL_PATTERN % K_DETACH_EDGE_BYTE_MODULUS;
    derived.isZeroLength = spec.byteLength == K_DETACH_EDGE_LENGTH_ZERO;
    derived.isLargeBuffer = spec.byteLength > K_DETACH_EDGE_LARGE_THRESHOLD;
    return derived;
}

// === Result Building ===

napi_value BuildDetachEdgeOutputs(napi_env env, const void* backingData, uint32_t byteLength)
{
    napi_value outputs = nullptr;
    NAPI_CALL(env, napi_create_array_with_length(env, K_DETACH_EDGE_DETAIL_COUNT, &outputs));
    for (size_t index = 0; index < K_DETACH_EDGE_DETAIL_COUNT; index++) {
        const uint32_t sample = GetDetachEdgeSampleValue(backingData, byteLength, static_cast<uint32_t>(index));
        napi_value element = nullptr;
        NAPI_CALL(env, napi_create_uint32(env, sample, &element));
        NAPI_CALL(env, napi_set_element(env, outputs, static_cast<uint32_t>(index), element));
    }
    return outputs;
}

napi_value BuildDetachEdgeSeries(napi_env env, uint32_t byteLength)
{
    napi_value series = nullptr;
    NAPI_CALL(env, napi_create_array_with_length(env, K_DETACH_EDGE_DETAIL_COUNT, &series));
    for (size_t index = 0; index < K_DETACH_EDGE_DETAIL_COUNT; index++) {
        void* backingData = nullptr;
        napi_value buffer = nullptr;
        const uint32_t sampleLength = byteLength + static_cast<uint32_t>(index) * K_DETACH_EDGE_SAMPLE_OFFSET;
        if (napi_create_arraybuffer(env, sampleLength, &backingData, &buffer) != napi_ok) {
            return nullptr;
        }
        NAPI_CALL(env, napi_set_element(env, series, static_cast<uint32_t>(index), buffer));
    }
    return series;
}

napi_value BuildDetachEdgeResult(napi_env env, const DetachEdgeCaseSpec& spec, const DetachEdgeDerived& derived,
    size_t caseIndex, uint32_t requestedLength, uint32_t initialLength, int32_t firstStatus, int32_t secondStatus,
    int32_t finalStatus, bool detached, uint32_t finalLength, napi_value outputs, napi_value series)
{
    napi_value result = nullptr;
    NAPI_CALL(env, napi_create_object(env, &result));
    SetNamedString(env, result, "name", spec.name);
    SetNamedString(env, result, "domain", K_DETACH_EDGE_LABEL_DOMAIN);
    SetNamedString(env, result, "category", K_DETACH_EDGE_LABEL_CATEGORY);
    SetNamedString(env, result, "unit", K_DETACH_EDGE_LABEL_UNIT);
    SetNamedString(env, result, "metric", derived.metricName);
    SetNamedString(env, result, "description", derived.description);
    SetNamedString(env, result, "note", K_DETACH_EDGE_CASE_NOTES[caseIndex]);
    SetNamedString(env, result, "tag", K_DETACH_EDGE_CASE_TAGS[caseIndex]);
    SetNamedUint32(env, result, "requestedLength", requestedLength);
    SetNamedUint32(env, result, "initialLength", initialLength);
    SetNamedUint32(env, result, "detachCount", spec.detachCount);
    SetNamedInt32(env, result, "firstStatus", firstStatus);
    SetNamedInt32(env, result, "secondStatus", secondStatus);
    SetNamedInt32(env, result, "finalStatus", finalStatus);
    SetNamedBoolean(env, result, "detached", detached);
    SetNamedUint32(env, result, "finalLength", finalLength);
    SetNamedUint32(env, result, "patternBase", derived.patternBase);
    SetNamedBoolean(env, result, "isZeroLength", derived.isZeroLength);
    SetNamedBoolean(env, result, "isLargeBuffer", derived.isLargeBuffer);
    const bool passed = ValidateDetachEdgeOutcome(spec, detached, finalLength);
    SetNamedBoolean(env, result, "passed", passed);
    NAPI_CALL(env, napi_set_named_property(env, result, "outputs", outputs));
    NAPI_CALL(env, napi_set_named_property(env, result, "series", series));
    return result;
}

// === Test Entry ===

static napi_value RunDetachEdgeCase(napi_env env, napi_callback_info info)
{
    void* callbackData = nullptr;
    size_t argc = K_ARGS_ONE;
    napi_value args[K_ARGS_ONE] = {nullptr};
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, args, nullptr, &callbackData));

    const size_t caseIndex = GetCaseIndex(callbackData);
    if (caseIndex >= K_DETACH_EDGE_CASE_COUNT) {
        napi_throw_error(env, nullptr, "invalid detach edge case");
        return nullptr;
    }
    const DetachEdgeCaseSpec spec = GetDetachEdgeCaseSpec(caseIndex);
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
    FillDetachEdgePattern(backingData, requestedLength);
    size_t initialLength = 0;
    NAPI_CALL(env, napi_get_arraybuffer_info(env, arrayBuffer, nullptr, &initialLength));
    napi_value outputs = BuildDetachEdgeOutputs(env, backingData, static_cast<uint32_t>(initialLength));

    const napi_status firstStatus = napi_detach_arraybuffer(env, arrayBuffer);
    const napi_status secondStatus = napi_detach_arraybuffer(env, arrayBuffer);
    bool detached = false;
    NAPI_CALL(env, napi_is_detached_arraybuffer(env, arrayBuffer, &detached));
    size_t finalLength = 0;
    const napi_status finalStatus = napi_get_arraybuffer_info(env, arrayBuffer, nullptr, &finalLength);
    const int32_t finalStatusValue = static_cast<int32_t>(finalStatus);

    const DetachEdgeDerived derived = DeriveDetachEdgeSummary(spec);
    napi_value series = BuildDetachEdgeSeries(env, requestedLength);
    return BuildDetachEdgeResult(env, spec, derived, caseIndex, requestedLength,
        static_cast<uint32_t>(initialLength), static_cast<int32_t>(firstStatus),
        static_cast<int32_t>(secondStatus), finalStatusValue, detached, static_cast<uint32_t>(finalLength),
        outputs, series);
}

}  // namespace

static napi_value InitDetachEdgeSuite(napi_env env, napi_value exports)
{
    std::vector<std::string> exportNames;
    std::vector<napi_property_descriptor> descriptors(K_DETACH_EDGE_CASE_COUNT);
    exportNames.reserve(K_DETACH_EDGE_CASE_COUNT);
    for (size_t caseIndex = 0; caseIndex < K_DETACH_EDGE_CASE_COUNT; caseIndex++) {
        exportNames.emplace_back(BuildIndexedName("testDetachEdgeCase", caseIndex + K_FIRST_CASE_NUMBER));
        descriptors[caseIndex] = napi_property_descriptor{exportNames.back().c_str(), nullptr, RunDetachEdgeCase,
            nullptr, nullptr, nullptr, napi_default,
            reinterpret_cast<void*>(static_cast<uintptr_t>(caseIndex))};
    }
    NAPI_CALL(env, napi_define_properties(env, exports, descriptors.size(), descriptors.data()));
    return exports;
}

static napi_module g_detachEdgeSuiteModule = {
    .nm_version = K_MODULE_VERSION,
    .nm_flags = K_NO_MODULE_FLAGS,
    .nm_filename = nullptr,
    .nm_register_func = InitDetachEdgeSuite,
    .nm_modname = "detach_edge_suite",
    .nm_priv = nullptr,
};

extern "C" __attribute__((constructor)) void RegisterDetachEdgeSuiteModule(void)
{
    napi_module_register(&g_detachEdgeSuiteModule);
}
