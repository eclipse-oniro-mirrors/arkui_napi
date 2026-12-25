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
constexpr size_t K_INSTANCE_DATA_CASE_COUNT = 20;
constexpr size_t K_FIRST_CASE_NUMBER = 1;
constexpr int K_CASE_NUMBER_WIDTH = 2;

// --- Mode Cycle ---
constexpr size_t K_INSTANCE_DATA_MODE_CYCLE = 3;
constexpr size_t K_INSTANCE_DATA_MODE_INDEX_ROUND_TRIP = 0;
constexpr size_t K_INSTANCE_DATA_MODE_INDEX_STATUS = 1;
constexpr size_t K_INSTANCE_DATA_MODE_INDEX_ECHO = 2;

// --- Instance Data Domain ---
constexpr int32_t K_INSTANCE_DATA_PAYLOAD_BASE = 100;
constexpr int32_t K_INSTANCE_DATA_PAYLOAD_STEP = 7;
constexpr int32_t K_INSTANCE_DATA_READ_DEFAULT = 0;
constexpr int32_t K_INSTANCE_DATA_SAMPLE_OFFSET = 2;
constexpr int32_t K_INSTANCE_DATA_SERIES_OFFSET = 5;

// --- Detail Count ---
constexpr size_t K_INSTANCE_DATA_DETAIL_COUNT = 5;

// --- Instance Data Labels ---
const char* const K_INSTANCE_DATA_LABEL_DOMAIN = "state";
const char* const K_INSTANCE_DATA_LABEL_CATEGORY = "instance_data";
const char* const K_INSTANCE_DATA_LABEL_UNIT = "values";
const char* const K_INSTANCE_DATA_NAME_ROUND_TRIP = "round_trip";
const char* const K_INSTANCE_DATA_NAME_STATUS = "status";
const char* const K_INSTANCE_DATA_NAME_ECHO = "echo";
const char* const K_INSTANCE_DATA_DESC_ROUND_TRIP = "store a payload and read it back from instance data";
const char* const K_INSTANCE_DATA_DESC_STATUS = "record set and get status codes for instance data";
const char* const K_INSTANCE_DATA_DESC_ECHO = "verify the stored payload echoes the provided value";

// --- Module Configuration ---
constexpr uint32_t K_MODULE_VERSION = 1;
constexpr uint32_t K_NO_MODULE_FLAGS = 0;

// === Types ===

enum class InstanceDataMetric {
    ROUND_TRIP,
    STATUS,
    ECHO,
};

struct InstanceDataCaseSpec {
    std::string name;
    size_t caseNumber;
    int32_t payload;
    bool expectedRoundTrip;
    InstanceDataMetric metric;
};

struct InstanceDataDerived {
    std::string metricName;
    std::string description;
    int32_t payloadPlusStep;
    int32_t doubledPayload;
    bool isPositivePayload;
};

// === Shared Instance Storage ===

static int32_t g_instanceDataPayload = 0;

// === Case Notes ===

const char* const K_INSTANCE_DATA_CASE_NOTES[K_INSTANCE_DATA_CASE_COUNT] = {
    "store the base payload and read it back",
    "record statuses for the base payload",
    "echo the base payload from instance data",
    "store a payload with a small step applied",
    "record statuses after a payload overwrite",
    "echo a payload stored twice in a row",
    "store a payload near the small edge",
    "record statuses for a wide payload value",
    "echo a payload from a mirrored pair",
    "store a payload after a double increment",
    "record statuses for a payload sharing low bits",
    "echo a payload sharing high bits",
    "store a payload from a mixed pattern",
    "record statuses for a dense sample set",
    "echo a payload from a sparse sample set",
    "store a payload from an alternating pattern",
    "record statuses for a repeating pattern",
    "echo a payload with a long tail",
    "store a payload near the final edge",
    "store the payload for the final case",
};

// === Case Tags ===

const char* const K_INSTANCE_DATA_CASE_TAGS[K_INSTANCE_DATA_CASE_COUNT] = {
    "base",
    "status",
    "echo",
    "small_step",
    "overwrite",
    "double_store",
    "small_edge",
    "wide_value",
    "mirror",
    "double_increment",
    "shared_low",
    "shared_high",
    "mixed",
    "dense",
    "sparse",
    "alternating",
    "repeating",
    "long_tail",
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

InstanceDataMetric ResolveInstanceDataMetric(size_t caseNumber)
{
    const size_t cycle = caseNumber % K_INSTANCE_DATA_MODE_CYCLE;
    if (cycle == K_INSTANCE_DATA_MODE_INDEX_ROUND_TRIP) {
        return InstanceDataMetric::ROUND_TRIP;
    }
    if (cycle == K_INSTANCE_DATA_MODE_INDEX_STATUS) {
        return InstanceDataMetric::STATUS;
    }
    if (cycle == K_INSTANCE_DATA_MODE_INDEX_ECHO) {
        return InstanceDataMetric::ECHO;
    }
    return InstanceDataMetric::ROUND_TRIP;
}

const char* GetInstanceDataMetricName(InstanceDataMetric metric)
{
    if (metric == InstanceDataMetric::STATUS) {
        return K_INSTANCE_DATA_NAME_STATUS;
    }
    if (metric == InstanceDataMetric::ECHO) {
        return K_INSTANCE_DATA_NAME_ECHO;
    }
    return K_INSTANCE_DATA_NAME_ROUND_TRIP;
}

const char* GetInstanceDataMetricDesc(InstanceDataMetric metric)
{
    if (metric == InstanceDataMetric::STATUS) {
        return K_INSTANCE_DATA_DESC_STATUS;
    }
    if (metric == InstanceDataMetric::ECHO) {
        return K_INSTANCE_DATA_DESC_ECHO;
    }
    return K_INSTANCE_DATA_DESC_ROUND_TRIP;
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

void FinalizeInstanceData(napi_env env, void* data, void* hint)
{
    (void)env;
    (void)data;
    (void)hint;
}

int32_t NextInstanceDataPayload(int32_t payload, size_t index)
{
    const int32_t offset = static_cast<int32_t>(index) * K_INSTANCE_DATA_SAMPLE_OFFSET;
    return payload + offset;
}

bool IsInstanceDataStatusOk(int32_t setStatus, int32_t getStatus)
{
    return setStatus == static_cast<int32_t>(napi_ok) && getStatus == static_cast<int32_t>(napi_ok);
}

// === Helpers: Outcome Validation ===

bool ValidateInstanceDataOutcome(const InstanceDataCaseSpec& spec, int32_t payload, int32_t readBack)
{
    if (readBack != payload) {
        return false;
    }
    return spec.expectedRoundTrip;
}

// === Case Spec ===

InstanceDataCaseSpec GetInstanceDataCaseSpec(size_t caseIndex)
{
    const size_t caseNumber = caseIndex + K_FIRST_CASE_NUMBER;
    const int32_t payload =
        K_INSTANCE_DATA_PAYLOAD_BASE + static_cast<int32_t>(caseNumber) * K_INSTANCE_DATA_PAYLOAD_STEP;
    return {
        BuildIndexedName("instanceDataCase", caseNumber),
        caseNumber,
        payload,
        true,
        ResolveInstanceDataMetric(caseNumber),
    };
}

InstanceDataDerived DeriveInstanceDataSummary(const InstanceDataCaseSpec& spec)
{
    InstanceDataDerived derived;
    derived.metricName = GetInstanceDataMetricName(spec.metric);
    derived.description = GetInstanceDataMetricDesc(spec.metric);
    derived.payloadPlusStep = spec.payload + K_INSTANCE_DATA_PAYLOAD_STEP;
    derived.doubledPayload = spec.payload * K_INSTANCE_DATA_SAMPLE_OFFSET;
    derived.isPositivePayload = spec.payload > K_INSTANCE_DATA_READ_DEFAULT;
    return derived;
}

// === Result Building ===

napi_value BuildInstanceDataOutputs(napi_env env, int32_t payload)
{
    napi_value outputs = nullptr;
    NAPI_CALL(env, napi_create_array_with_length(env, K_INSTANCE_DATA_DETAIL_COUNT, &outputs));
    for (size_t index = 0; index < K_INSTANCE_DATA_DETAIL_COUNT; index++) {
        g_instanceDataPayload = NextInstanceDataPayload(payload, index);
        void* storedData = nullptr;
        int32_t readBack = K_INSTANCE_DATA_READ_DEFAULT;
        if (napi_set_instance_data(env, &g_instanceDataPayload, FinalizeInstanceData, nullptr) == napi_ok &&
            napi_get_instance_data(env, &storedData) == napi_ok && storedData != nullptr) {
            readBack = *static_cast<int32_t*>(storedData);
        }
        napi_value element = nullptr;
        NAPI_CALL(env, napi_create_int32(env, readBack, &element));
        NAPI_CALL(env, napi_set_element(env, outputs, static_cast<uint32_t>(index), element));
    }
    return outputs;
}

napi_value BuildInstanceDataSeries(napi_env env, int32_t payload)
{
    napi_value series = nullptr;
    NAPI_CALL(env, napi_create_array_with_length(env, K_INSTANCE_DATA_DETAIL_COUNT, &series));
    for (size_t index = 0; index < K_INSTANCE_DATA_DETAIL_COUNT; index++) {
        g_instanceDataPayload = payload + static_cast<int32_t>(index) * K_INSTANCE_DATA_SERIES_OFFSET;
        const napi_status setStatus =
            napi_set_instance_data(env, &g_instanceDataPayload, FinalizeInstanceData, nullptr);
        napi_value element = nullptr;
        NAPI_CALL(env, napi_create_int32(env, static_cast<int32_t>(setStatus), &element));
        NAPI_CALL(env, napi_set_element(env, series, static_cast<uint32_t>(index), element));
    }
    return series;
}

napi_value BuildInstanceDataResult(napi_env env, const InstanceDataCaseSpec& spec,
    const InstanceDataDerived& derived, size_t caseIndex, int32_t payload, int32_t readBack, int32_t setStatus,
    int32_t getStatus, napi_value outputs, napi_value series)
{
    napi_value result = nullptr;
    NAPI_CALL(env, napi_create_object(env, &result));
    SetNamedString(env, result, "name", spec.name);
    SetNamedString(env, result, "domain", K_INSTANCE_DATA_LABEL_DOMAIN);
    SetNamedString(env, result, "category", K_INSTANCE_DATA_LABEL_CATEGORY);
    SetNamedString(env, result, "unit", K_INSTANCE_DATA_LABEL_UNIT);
    SetNamedString(env, result, "metric", derived.metricName);
    SetNamedString(env, result, "description", derived.description);
    SetNamedString(env, result, "note", K_INSTANCE_DATA_CASE_NOTES[caseIndex]);
    SetNamedString(env, result, "tag", K_INSTANCE_DATA_CASE_TAGS[caseIndex]);
    SetNamedInt32(env, result, "payload", payload);
    SetNamedInt32(env, result, "readBack", readBack);
    SetNamedInt32(env, result, "setStatus", setStatus);
    SetNamedInt32(env, result, "getStatus", getStatus);
    SetNamedBoolean(env, result, "statusesOk", IsInstanceDataStatusOk(setStatus, getStatus));
    SetNamedBoolean(env, result, "expectedRoundTrip", spec.expectedRoundTrip);
    SetNamedInt32(env, result, "payloadPlusStep", derived.payloadPlusStep);
    SetNamedInt32(env, result, "doubledPayload", derived.doubledPayload);
    SetNamedBoolean(env, result, "isPositivePayload", derived.isPositivePayload);
    const bool passed = ValidateInstanceDataOutcome(spec, payload, readBack);
    SetNamedBoolean(env, result, "passed", passed);
    NAPI_CALL(env, napi_set_named_property(env, result, "outputs", outputs));
    NAPI_CALL(env, napi_set_named_property(env, result, "series", series));
    return result;
}

// === Test Entry ===

static napi_value RunInstanceDataCase(napi_env env, napi_callback_info info)
{
    void* callbackData = nullptr;
    size_t argc = K_ARGS_ONE;
    napi_value args[K_ARGS_ONE] = {nullptr};
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, args, nullptr, &callbackData));

    const size_t caseIndex = GetCaseIndex(callbackData);
    if (caseIndex >= K_INSTANCE_DATA_CASE_COUNT) {
        napi_throw_error(env, nullptr, "invalid instance data case");
        return nullptr;
    }
    const InstanceDataCaseSpec spec = GetInstanceDataCaseSpec(caseIndex);
    int32_t payload = spec.payload;
    if (argc >= K_ARGS_ONE &&
        !ReadInt32(env, args[K_ARG_INDEX_FIRST], "payload must be a number", &payload)) {
        return nullptr;
    }

    napi_value outputs = BuildInstanceDataOutputs(env, payload);
    g_instanceDataPayload = payload;
    const napi_status setStatus = napi_set_instance_data(env, &g_instanceDataPayload, FinalizeInstanceData, nullptr);
    void* storedData = nullptr;
    const napi_status getStatus = napi_get_instance_data(env, &storedData);
    int32_t readBack = K_INSTANCE_DATA_READ_DEFAULT;
    if (getStatus == napi_ok && storedData != nullptr) {
        readBack = *static_cast<int32_t*>(storedData);
    }

    const InstanceDataDerived derived = DeriveInstanceDataSummary(spec);
    napi_value series = BuildInstanceDataSeries(env, payload);
    return BuildInstanceDataResult(env, spec, derived, caseIndex, payload, readBack,
        static_cast<int32_t>(setStatus), static_cast<int32_t>(getStatus), outputs, series);
}

}  // namespace

static napi_value InitInstanceDataSuite(napi_env env, napi_value exports)
{
    std::vector<std::string> exportNames;
    std::vector<napi_property_descriptor> descriptors(K_INSTANCE_DATA_CASE_COUNT);
    exportNames.reserve(K_INSTANCE_DATA_CASE_COUNT);
    for (size_t caseIndex = 0; caseIndex < K_INSTANCE_DATA_CASE_COUNT; caseIndex++) {
        exportNames.emplace_back(BuildIndexedName("testInstanceDataCase", caseIndex + K_FIRST_CASE_NUMBER));
        descriptors[caseIndex] = napi_property_descriptor{exportNames.back().c_str(), nullptr, RunInstanceDataCase,
            nullptr, nullptr, nullptr, napi_default,
            reinterpret_cast<void*>(static_cast<uintptr_t>(caseIndex))};
    }
    NAPI_CALL(env, napi_define_properties(env, exports, descriptors.size(), descriptors.data()));
    return exports;
}

static napi_module g_instanceDataSuiteModule = {
    .nm_version = K_MODULE_VERSION,
    .nm_flags = K_NO_MODULE_FLAGS,
    .nm_filename = nullptr,
    .nm_register_func = InitInstanceDataSuite,
    .nm_modname = "instance_data_suite",
    .nm_priv = nullptr,
};

extern "C" __attribute__((constructor)) void RegisterInstanceDataSuiteModule(void)
{
    napi_module_register(&g_instanceDataSuiteModule);
}
