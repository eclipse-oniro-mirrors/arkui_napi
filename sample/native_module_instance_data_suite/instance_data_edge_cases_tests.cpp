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
constexpr size_t K_INSTANCE_DATA_EDGE_CASE_COUNT = 20;
constexpr size_t K_FIRST_CASE_NUMBER = 1;
constexpr int K_CASE_NUMBER_WIDTH = 2;

// --- Mode Cycle ---
constexpr size_t K_INSTANCE_DATA_EDGE_MODE_CYCLE = 4;
constexpr size_t K_INSTANCE_DATA_EDGE_MODE_INDEX_OVERWRITE = 0;
constexpr size_t K_INSTANCE_DATA_EDGE_MODE_INDEX_NEGATIVE = 1;
constexpr size_t K_INSTANCE_DATA_EDGE_MODE_INDEX_MINIMUM = 2;
constexpr size_t K_INSTANCE_DATA_EDGE_MODE_INDEX_MAXIMUM = 3;

// --- Instance Data Edge Domain ---
constexpr int32_t K_INSTANCE_DATA_EDGE_NEGATIVE_BASE = -350;
constexpr int32_t K_INSTANCE_DATA_EDGE_NEGATIVE_STEP = -17;
constexpr int32_t K_INSTANCE_DATA_EDGE_MINIMUM = -2147483647;
constexpr int32_t K_INSTANCE_DATA_EDGE_MAXIMUM = 2147483646;
constexpr int32_t K_INSTANCE_DATA_EDGE_READ_DEFAULT = 0;
constexpr int32_t K_INSTANCE_DATA_EDGE_SAMPLE_OFFSET = 2;
constexpr int32_t K_INSTANCE_DATA_EDGE_SERIES_OFFSET = 5;

// --- Detail Count ---
constexpr size_t K_INSTANCE_DATA_EDGE_DETAIL_COUNT = 5;

// --- Instance Data Edge Labels ---
const char* const K_INSTANCE_DATA_EDGE_LABEL_DOMAIN = "state";
const char* const K_INSTANCE_DATA_EDGE_LABEL_CATEGORY = "instance_data_edge";
const char* const K_INSTANCE_DATA_EDGE_LABEL_UNIT = "values";
const char* const K_INSTANCE_DATA_EDGE_NAME_OVERWRITE = "overwrite_twice";
const char* const K_INSTANCE_DATA_EDGE_NAME_NEGATIVE = "negative_payload";
const char* const K_INSTANCE_DATA_EDGE_NAME_MINIMUM = "minimum_payload";
const char* const K_INSTANCE_DATA_EDGE_NAME_MAXIMUM = "maximum_payload";
const char* const K_INSTANCE_DATA_EDGE_DESC_OVERWRITE = "store a payload and overwrite it before reading back";
const char* const K_INSTANCE_DATA_EDGE_DESC_NEGATIVE = "store a negative payload and read it back";
const char* const K_INSTANCE_DATA_EDGE_DESC_MINIMUM = "store the smallest payload and read it back";
const char* const K_INSTANCE_DATA_EDGE_DESC_MAXIMUM = "store the largest payload and read it back";

// --- Module Configuration ---
constexpr uint32_t K_MODULE_VERSION = 1;
constexpr uint32_t K_NO_MODULE_FLAGS = 0;

// === Types ===

enum class InstanceDataEdgeMetric {
    OVERWRITE_TWICE,
    NEGATIVE_PAYLOAD,
    MINIMUM_PAYLOAD,
    MAXIMUM_PAYLOAD,
};

struct InstanceDataEdgeCaseSpec {
    std::string name;
    size_t caseNumber;
    int32_t payload;
    int32_t overwritePayload;
    bool expectedRoundTrip;
    InstanceDataEdgeMetric metric;
};

struct InstanceDataEdgeDerived {
    std::string metricName;
    std::string description;
    int32_t doubledPayload;
    bool isNegativePayload;
    bool isExtremePayload;
};

// === Shared Instance Storage ===

static int32_t g_instanceDataEdgePayload = 0;

// === Case Notes ===

const char* const K_INSTANCE_DATA_EDGE_CASE_NOTES[K_INSTANCE_DATA_EDGE_CASE_COUNT] = {
    "store a payload and overwrite it before reading back",
    "store a negative payload and read it back",
    "store the smallest payload and read it back",
    "store the largest payload and read it back",
    "verify the overwrite wins over the first store",
    "verify a negative payload survives the round trip",
    "verify the smallest payload echoes correctly",
    "verify the largest payload echoes correctly",
    "overwrite a negative payload with a positive one",
    "overwrite a positive payload with a negative one",
    "record statuses for a double overwrite flow",
    "verify a near minimum payload round trip",
    "store a payload sharing low bits twice",
    "store a payload sharing high bits twice",
    "verify a mixed overwrite and read back flow",
    "record statuses for a dense overwrite cycle",
    "verify a sparse overwrite round trip",
    "record statuses for a long overwrite chain",
    "store a near maximum payload twice",
    "store the final edge payload value",
};

// === Case Tags ===

const char* const K_INSTANCE_DATA_EDGE_CASE_TAGS[K_INSTANCE_DATA_EDGE_CASE_COUNT] = {
    "overwrite",
    "negative",
    "minimum",
    "maximum",
    "overwrite_wins",
    "negative_round",
    "minimum_echo",
    "maximum_echo",
    "neg_to_pos",
    "pos_to_neg",
    "double_status",
    "near_minimum",
    "shared_low",
    "shared_high",
    "mixed_flow",
    "dense_cycle",
    "sparse_round",
    "long_chain",
    "near_maximum",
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

InstanceDataEdgeMetric ResolveInstanceDataEdgeMetric(size_t caseNumber)
{
    const size_t cycle = caseNumber % K_INSTANCE_DATA_EDGE_MODE_CYCLE;
    if (cycle == K_INSTANCE_DATA_EDGE_MODE_INDEX_OVERWRITE) {
        return InstanceDataEdgeMetric::OVERWRITE_TWICE;
    }
    if (cycle == K_INSTANCE_DATA_EDGE_MODE_INDEX_NEGATIVE) {
        return InstanceDataEdgeMetric::NEGATIVE_PAYLOAD;
    }
    if (cycle == K_INSTANCE_DATA_EDGE_MODE_INDEX_MINIMUM) {
        return InstanceDataEdgeMetric::MINIMUM_PAYLOAD;
    }
    if (cycle == K_INSTANCE_DATA_EDGE_MODE_INDEX_MAXIMUM) {
        return InstanceDataEdgeMetric::MAXIMUM_PAYLOAD;
    }
    return InstanceDataEdgeMetric::MAXIMUM_PAYLOAD;
}

const char* GetInstanceDataEdgeMetricName(InstanceDataEdgeMetric metric)
{
    if (metric == InstanceDataEdgeMetric::OVERWRITE_TWICE) {
        return K_INSTANCE_DATA_EDGE_NAME_OVERWRITE;
    }
    if (metric == InstanceDataEdgeMetric::NEGATIVE_PAYLOAD) {
        return K_INSTANCE_DATA_EDGE_NAME_NEGATIVE;
    }
    if (metric == InstanceDataEdgeMetric::MINIMUM_PAYLOAD) {
        return K_INSTANCE_DATA_EDGE_NAME_MINIMUM;
    }
    return K_INSTANCE_DATA_EDGE_NAME_MAXIMUM;
}

const char* GetInstanceDataEdgeMetricDesc(InstanceDataEdgeMetric metric)
{
    if (metric == InstanceDataEdgeMetric::OVERWRITE_TWICE) {
        return K_INSTANCE_DATA_EDGE_DESC_OVERWRITE;
    }
    if (metric == InstanceDataEdgeMetric::NEGATIVE_PAYLOAD) {
        return K_INSTANCE_DATA_EDGE_DESC_NEGATIVE;
    }
    if (metric == InstanceDataEdgeMetric::MINIMUM_PAYLOAD) {
        return K_INSTANCE_DATA_EDGE_DESC_MINIMUM;
    }
    return K_INSTANCE_DATA_EDGE_DESC_MAXIMUM;
}

int32_t ResolveInstanceDataEdgePayload(size_t caseNumber)
{
    const size_t cycle = caseNumber % K_INSTANCE_DATA_EDGE_MODE_CYCLE;
    if (cycle == K_INSTANCE_DATA_EDGE_MODE_INDEX_OVERWRITE) {
        return static_cast<int32_t>(caseNumber) * K_INSTANCE_DATA_EDGE_SAMPLE_OFFSET;
    }
    if (cycle == K_INSTANCE_DATA_EDGE_MODE_INDEX_NEGATIVE) {
        return K_INSTANCE_DATA_EDGE_NEGATIVE_BASE + static_cast<int32_t>(caseNumber) *
            K_INSTANCE_DATA_EDGE_NEGATIVE_STEP;
    }
    if (cycle == K_INSTANCE_DATA_EDGE_MODE_INDEX_MINIMUM) {
        return K_INSTANCE_DATA_EDGE_MINIMUM;
    }
    return K_INSTANCE_DATA_EDGE_MAXIMUM;
}

// === Helpers: Value Reading ===

bool ReadInt32(napi_env env, napi_value value, const char* message, int32_t* result)
{
    napi_valuetype type = napi_undefined;
    if (napi_typeof(env, value, &type) != napi_ok) {
        return false;
    }
    if (type != napi_number) {
        napi_throw_type_error(env, nullptr, message);
        return false;
    }
    return napi_get_value_int32(env, value, result) == napi_ok;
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

void FinalizeInstanceDataEdge(napi_env env, void* data, void* hint)
{
    (void)env;
    (void)data;
    (void)hint;
}

// === Helpers: Outcome Validation ===

bool ValidateInstanceDataEdgeOutcome(const InstanceDataEdgeCaseSpec& spec, int32_t readBack, int32_t lastStored)
{
    if (readBack != lastStored) {
        return false;
    }
    return spec.expectedRoundTrip;
}

// === Case Spec ===

InstanceDataEdgeCaseSpec GetInstanceDataEdgeCaseSpec(size_t caseIndex)
{
    const size_t caseNumber = caseIndex + K_FIRST_CASE_NUMBER;
    const int32_t payload = ResolveInstanceDataEdgePayload(caseNumber);
    const int32_t overwritePayload = payload + K_INSTANCE_DATA_EDGE_SERIES_OFFSET;
    return {
        BuildIndexedName("instanceDataEdgeCase", caseNumber),
        caseNumber,
        payload,
        overwritePayload,
        true,
        ResolveInstanceDataEdgeMetric(caseNumber),
    };
}

InstanceDataEdgeDerived DeriveInstanceDataEdgeSummary(const InstanceDataEdgeCaseSpec& spec)
{
    InstanceDataEdgeDerived derived;
    derived.metricName = GetInstanceDataEdgeMetricName(spec.metric);
    derived.description = GetInstanceDataEdgeMetricDesc(spec.metric);
    derived.doubledPayload = spec.payload * K_INSTANCE_DATA_EDGE_SAMPLE_OFFSET;
    derived.isNegativePayload = spec.payload < K_INSTANCE_DATA_EDGE_READ_DEFAULT;
    derived.isExtremePayload = spec.payload == K_INSTANCE_DATA_EDGE_MINIMUM ||
        spec.payload == K_INSTANCE_DATA_EDGE_MAXIMUM;
    return derived;
}

// === Result Building ===

napi_value BuildInstanceDataEdgeOutputs(napi_env env, int32_t payload)
{
    napi_value outputs = nullptr;
    NAPI_CALL(env, napi_create_array_with_length(env, K_INSTANCE_DATA_EDGE_DETAIL_COUNT, &outputs));
    for (size_t index = 0; index < K_INSTANCE_DATA_EDGE_DETAIL_COUNT; index++) {
        g_instanceDataEdgePayload = payload + static_cast<int32_t>(index) * K_INSTANCE_DATA_EDGE_SAMPLE_OFFSET;
        void* storedData = nullptr;
        int32_t readBack = K_INSTANCE_DATA_EDGE_READ_DEFAULT;
        if (napi_set_instance_data(env, &g_instanceDataEdgePayload, FinalizeInstanceDataEdge, nullptr) == napi_ok &&
            napi_get_instance_data(env, &storedData) == napi_ok && storedData != nullptr) {
            readBack = *static_cast<int32_t*>(storedData);
        }
        napi_value element = nullptr;
        NAPI_CALL(env, napi_create_int32(env, readBack, &element));
        NAPI_CALL(env, napi_set_element(env, outputs, static_cast<uint32_t>(index), element));
    }
    return outputs;
}

napi_value BuildInstanceDataEdgeSeries(napi_env env, int32_t payload)
{
    napi_value series = nullptr;
    NAPI_CALL(env, napi_create_array_with_length(env, K_INSTANCE_DATA_EDGE_DETAIL_COUNT, &series));
    for (size_t index = 0; index < K_INSTANCE_DATA_EDGE_DETAIL_COUNT; index++) {
        g_instanceDataEdgePayload = payload + static_cast<int32_t>(index) * K_INSTANCE_DATA_EDGE_SERIES_OFFSET;
        const napi_status setStatus =
            napi_set_instance_data(env, &g_instanceDataEdgePayload, FinalizeInstanceDataEdge, nullptr);
        napi_value element = nullptr;
        NAPI_CALL(env, napi_create_int32(env, static_cast<int32_t>(setStatus), &element));
        NAPI_CALL(env, napi_set_element(env, series, static_cast<uint32_t>(index), element));
    }
    return series;
}

napi_value BuildInstanceDataEdgeResult(napi_env env, const InstanceDataEdgeCaseSpec& spec,
    const InstanceDataEdgeDerived& derived, size_t caseIndex, int32_t payload, int32_t readBack,
    int32_t lastStored, int32_t setStatus, int32_t getStatus, napi_value outputs, napi_value series)
{
    napi_value result = nullptr;
    NAPI_CALL(env, napi_create_object(env, &result));
    SetNamedString(env, result, "name", spec.name);
    SetNamedString(env, result, "domain", K_INSTANCE_DATA_EDGE_LABEL_DOMAIN);
    SetNamedString(env, result, "category", K_INSTANCE_DATA_EDGE_LABEL_CATEGORY);
    SetNamedString(env, result, "unit", K_INSTANCE_DATA_EDGE_LABEL_UNIT);
    SetNamedString(env, result, "metric", derived.metricName);
    SetNamedString(env, result, "description", derived.description);
    SetNamedString(env, result, "note", K_INSTANCE_DATA_EDGE_CASE_NOTES[caseIndex]);
    SetNamedString(env, result, "tag", K_INSTANCE_DATA_EDGE_CASE_TAGS[caseIndex]);
    SetNamedInt32(env, result, "payload", payload);
    SetNamedInt32(env, result, "overwritePayload", spec.overwritePayload);
    SetNamedInt32(env, result, "lastStored", lastStored);
    SetNamedInt32(env, result, "readBack", readBack);
    SetNamedInt32(env, result, "setStatus", setStatus);
    SetNamedInt32(env, result, "getStatus", getStatus);
    SetNamedBoolean(env, result, "expectedRoundTrip", spec.expectedRoundTrip);
    SetNamedInt32(env, result, "doubledPayload", derived.doubledPayload);
    SetNamedBoolean(env, result, "isNegativePayload", derived.isNegativePayload);
    SetNamedBoolean(env, result, "isExtremePayload", derived.isExtremePayload);
    const bool passed = ValidateInstanceDataEdgeOutcome(spec, readBack, lastStored);
    SetNamedBoolean(env, result, "passed", passed);
    NAPI_CALL(env, napi_set_named_property(env, result, "outputs", outputs));
    NAPI_CALL(env, napi_set_named_property(env, result, "series", series));
    return result;
}

// === Test Entry ===

static napi_value RunInstanceDataEdgeCase(napi_env env, napi_callback_info info)
{
    void* callbackData = nullptr;
    size_t argc = K_ARGS_ONE;
    napi_value args[K_ARGS_ONE] = {nullptr};
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, args, nullptr, &callbackData));

    const size_t caseIndex = GetCaseIndex(callbackData);
    if (caseIndex >= K_INSTANCE_DATA_EDGE_CASE_COUNT) {
        napi_throw_error(env, nullptr, "invalid instance data edge case");
        return nullptr;
    }
    const InstanceDataEdgeCaseSpec spec = GetInstanceDataEdgeCaseSpec(caseIndex);
    int32_t payload = spec.payload;
    if (argc >= K_ARGS_ONE &&
        !ReadInt32(env, args[K_ARG_INDEX_FIRST], "payload must be a number", &payload)) {
        return nullptr;
    }

    napi_value outputs = BuildInstanceDataEdgeOutputs(env, payload);
    g_instanceDataEdgePayload = payload;
    const napi_status firstStatus =
        napi_set_instance_data(env, &g_instanceDataEdgePayload, FinalizeInstanceDataEdge, nullptr);
    g_instanceDataEdgePayload = spec.overwritePayload;
    const napi_status secondStatus =
        napi_set_instance_data(env, &g_instanceDataEdgePayload, FinalizeInstanceDataEdge, nullptr);
    const int32_t lastStored = g_instanceDataEdgePayload;
    void* storedData = nullptr;
    const napi_status getStatus = napi_get_instance_data(env, &storedData);
    int32_t readBack = K_INSTANCE_DATA_EDGE_READ_DEFAULT;
    if (getStatus == napi_ok && storedData != nullptr) {
        readBack = *static_cast<int32_t*>(storedData);
    }

    const InstanceDataEdgeDerived derived = DeriveInstanceDataEdgeSummary(spec);
    const int32_t setStatusValue = firstStatus == napi_ok ? static_cast<int32_t>(firstStatus) :
        static_cast<int32_t>(secondStatus);
    napi_value series = BuildInstanceDataEdgeSeries(env, payload);
    return BuildInstanceDataEdgeResult(env, spec, derived, caseIndex, payload, readBack, lastStored,
        setStatusValue, static_cast<int32_t>(getStatus), outputs, series);
}

}  // namespace

static napi_value InitInstanceDataEdgeSuite(napi_env env, napi_value exports)
{
    std::vector<std::string> exportNames;
    std::vector<napi_property_descriptor> descriptors(K_INSTANCE_DATA_EDGE_CASE_COUNT);
    exportNames.reserve(K_INSTANCE_DATA_EDGE_CASE_COUNT);
    for (size_t caseIndex = 0; caseIndex < K_INSTANCE_DATA_EDGE_CASE_COUNT; caseIndex++) {
        exportNames.emplace_back(
            BuildIndexedName("testInstanceDataEdgeCase", caseIndex + K_FIRST_CASE_NUMBER));
        descriptors[caseIndex] =
            napi_property_descriptor{exportNames.back().c_str(), nullptr, RunInstanceDataEdgeCase, nullptr,
            nullptr, nullptr, napi_default, reinterpret_cast<void*>(static_cast<uintptr_t>(caseIndex))};
    }
    NAPI_CALL(env, napi_define_properties(env, exports, descriptors.size(), descriptors.data()));
    return exports;
}

static napi_module g_instanceDataEdgeSuiteModule = {
    .nm_version = K_MODULE_VERSION,
    .nm_flags = K_NO_MODULE_FLAGS,
    .nm_filename = nullptr,
    .nm_register_func = InitInstanceDataEdgeSuite,
    .nm_modname = "instance_data_edge_suite",
    .nm_priv = nullptr,
};

extern "C" __attribute__((constructor)) void RegisterInstanceDataEdgeSuiteModule(void)
{
    napi_module_register(&g_instanceDataEdgeSuiteModule);
}
