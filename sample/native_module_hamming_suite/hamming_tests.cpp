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
constexpr size_t K_ARGS_TWO = 2;

// --- Argument Indices ---
constexpr size_t K_ARG_INDEX_FIRST = 0;
constexpr size_t K_ARG_INDEX_SECOND = 1;

// --- Case Count ---
constexpr size_t K_HAMMING_CASE_COUNT = 20;
constexpr size_t K_FIRST_CASE_NUMBER = 1;
constexpr int K_CASE_NUMBER_WIDTH = 2;

// --- Metric Cycle ---
constexpr size_t K_HAMMING_METRIC_CYCLE = 3;
constexpr size_t K_HAMMING_METRIC_INDEX_WEIGHT = 0;
constexpr size_t K_HAMMING_METRIC_INDEX_DISTANCE = 1;
constexpr size_t K_HAMMING_METRIC_INDEX_PAIRS = 2;

// --- Hamming Domain ---
constexpr uint32_t K_HAMMING_VALUE_BASE = 12;
constexpr uint32_t K_HAMMING_VALUE_STEP = 29;
constexpr uint32_t K_HAMMING_PAIR_OFFSET = 3;
constexpr uint32_t K_HAMMING_BIT_MASK = 1;
constexpr uint32_t K_HAMMING_BIT_SHIFT_UNIT = 1;
constexpr int32_t K_HAMMING_PAIR_SCALE = 2;

// --- Detail Count ---
constexpr size_t K_HAMMING_DETAIL_COUNT = 8;

// --- Hamming Labels ---
const char* const K_HAMMING_LABEL_DOMAIN = "bitwise";
const char* const K_HAMMING_LABEL_CATEGORY = "hamming";
const char* const K_HAMMING_LABEL_UNIT = "bits";
const char* const K_HAMMING_NAME_WEIGHT = "weight";
const char* const K_HAMMING_NAME_DISTANCE = "distance";
const char* const K_HAMMING_NAME_PAIRS = "pairs";
const char* const K_HAMMING_DESC_WEIGHT = "count set bits of each input value";
const char* const K_HAMMING_DESC_DISTANCE = "count differing bit positions of the two values";
const char* const K_HAMMING_DESC_PAIRS = "report bit pairs from the lowest bit positions";

// --- Module Configuration ---
constexpr uint32_t K_MODULE_VERSION = 1;
constexpr uint32_t K_NO_MODULE_FLAGS = 0;

// === Types ===

enum class HammingMetric {
    WEIGHT,
    DISTANCE,
    PAIRS,
};

struct HammingCaseSpec {
    std::string name;
    size_t caseNumber;
    uint32_t valueA;
    uint32_t valueB;
    int32_t weightA;
    int32_t weightB;
    int32_t distance;
    HammingMetric metric;
};

struct HammingDerived {
    std::string metricName;
    std::string description;
    int32_t score;
    int32_t weightBalance;
    bool weightsNonNegative;
    bool distanceNonNegative;
};

// === Case Notes ===

const char* const K_HAMMING_CASE_NOTES[K_HAMMING_CASE_COUNT] = {
    "weight of the base pair with a small step",
    "distance between adjacent step values",
    "bit pairs listed from the lowest positions",
    "weight balance after shifting the base",
    "distance emphasis on differing middle bits",
    "pairs review for a wide bit spread",
    "weight check with an odd step value",
    "distance check across a narrow spread",
    "pairs collected while values differ by one",
    "weight of both values after a double step",
    "distance between mirrored bit patterns",
    "pairs sampled over alternating bits",
    "weight focus on the higher byte",
    "distance focus on the lower byte",
    "pairs from a mixed pattern base",
    "weight of values sharing low bits",
    "distance of values sharing high bits",
    "pairs for the dense pattern case",
    "weight for the sparse pattern case",
    "distance summary for the final case",
};

// === Case Tags ===

const char* const K_HAMMING_CASE_TAGS[K_HAMMING_CASE_COUNT] = {
    "base",
    "adjacent",
    "low_pairs",
    "shifted",
    "middle",
    "wide",
    "odd_step",
    "narrow",
    "diff_one",
    "double_step",
    "mirror",
    "alternating",
    "high_byte",
    "low_byte",
    "mixed",
    "shared_low",
    "shared_high",
    "dense",
    "sparse",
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

HammingMetric ResolveHammingMetric(size_t caseNumber)
{
    const size_t cycle = caseNumber % K_HAMMING_METRIC_CYCLE;
    if (cycle == K_HAMMING_METRIC_INDEX_WEIGHT) {
        return HammingMetric::WEIGHT;
    }
    if (cycle == K_HAMMING_METRIC_INDEX_DISTANCE) {
        return HammingMetric::DISTANCE;
    }
    if (cycle == K_HAMMING_METRIC_INDEX_PAIRS) {
        return HammingMetric::PAIRS;
    }
    return HammingMetric::WEIGHT;
}

const char* GetHammingMetricName(HammingMetric metric)
{
    if (metric == HammingMetric::DISTANCE) {
        return K_HAMMING_NAME_DISTANCE;
    }
    if (metric == HammingMetric::PAIRS) {
        return K_HAMMING_NAME_PAIRS;
    }
    return K_HAMMING_NAME_WEIGHT;
}

const char* GetHammingMetricDesc(HammingMetric metric)
{
    if (metric == HammingMetric::DISTANCE) {
        return K_HAMMING_DESC_DISTANCE;
    }
    if (metric == HammingMetric::PAIRS) {
        return K_HAMMING_DESC_PAIRS;
    }
    return K_HAMMING_DESC_WEIGHT;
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

int32_t CountBits(uint32_t value)
{
    int32_t count = 0;
    uint32_t remaining = value;
    while (remaining > 0) {
        count += static_cast<int32_t>(remaining & K_HAMMING_BIT_MASK);
        remaining = remaining >> K_HAMMING_BIT_SHIFT_UNIT;
    }
    return count;
}

int32_t HammingDistance(uint32_t valueA, uint32_t valueB)
{
    return CountBits(valueA ^ valueB);
}

// === Helpers: Outcome Validation ===

bool ValidateHammingOutcome(const HammingCaseSpec& spec, int32_t weightA, int32_t weightB, int32_t distance)
{
    if (weightA != spec.weightA) {
        return false;
    }
    if (weightB != spec.weightB) {
        return false;
    }
    return distance == spec.distance;
}

// === Case Spec ===

HammingCaseSpec GetHammingCaseSpec(size_t caseIndex)
{
    const size_t caseNumber = caseIndex + K_FIRST_CASE_NUMBER;
    const uint32_t valueA = K_HAMMING_VALUE_BASE + static_cast<uint32_t>(caseNumber) * K_HAMMING_VALUE_STEP;
    const uint32_t valueB = valueA + K_HAMMING_PAIR_OFFSET + static_cast<uint32_t>(caseNumber);
    return {
        BuildIndexedName("hammingCase", caseNumber),
        caseNumber,
        valueA,
        valueB,
        CountBits(valueA),
        CountBits(valueB),
        HammingDistance(valueA, valueB),
        ResolveHammingMetric(caseNumber),
    };
}

HammingDerived DeriveHammingSummary(const HammingCaseSpec& spec)
{
    HammingDerived derived;
    derived.metricName = GetHammingMetricName(spec.metric);
    derived.description = GetHammingMetricDesc(spec.metric);
    derived.score = spec.weightA + spec.weightB + spec.distance;
    derived.weightBalance = spec.weightA - spec.weightB;
    derived.weightsNonNegative = spec.weightA >= 0 && spec.weightB >= 0;
    derived.distanceNonNegative = spec.distance >= 0;
    return derived;
}

// === Result Building ===

napi_value BuildHammingOutputs(napi_env env, uint32_t valueA, uint32_t valueB)
{
    napi_value outputs = nullptr;
    NAPI_CALL(env, napi_create_array_with_length(env, K_HAMMING_DETAIL_COUNT, &outputs));
    for (size_t index = 0; index < K_HAMMING_DETAIL_COUNT; index++) {
        const uint32_t bitA = (valueA >> index) & K_HAMMING_BIT_MASK;
        const uint32_t bitB = (valueB >> index) & K_HAMMING_BIT_MASK;
        const int32_t bitPair = static_cast<int32_t>(bitA + bitB * K_HAMMING_PAIR_SCALE);
        napi_value element = nullptr;
        NAPI_CALL(env, napi_create_int32(env, bitPair, &element));
        NAPI_CALL(env, napi_set_element(env, outputs, static_cast<uint32_t>(index), element));
    }
    return outputs;
}

napi_value BuildHammingSeries(napi_env env, uint32_t valueA)
{
    napi_value series = nullptr;
    NAPI_CALL(env, napi_create_array_with_length(env, K_HAMMING_DETAIL_COUNT, &series));
    for (size_t index = 0; index < K_HAMMING_DETAIL_COUNT; index++) {
        const uint32_t shifted = valueA >> (index * K_HAMMING_PAIR_SCALE);
        const int32_t weight = CountBits(shifted);
        napi_value element = nullptr;
        NAPI_CALL(env, napi_create_int32(env, weight, &element));
        NAPI_CALL(env, napi_set_element(env, series, static_cast<uint32_t>(index), element));
    }
    return series;
}

napi_value BuildHammingResult(napi_env env, const HammingCaseSpec& spec, const HammingDerived& derived,
    size_t caseIndex, int32_t weightA, int32_t weightB, int32_t distance, napi_value outputs, napi_value series)
{
    napi_value result = nullptr;
    NAPI_CALL(env, napi_create_object(env, &result));
    SetNamedString(env, result, "name", spec.name);
    SetNamedString(env, result, "domain", K_HAMMING_LABEL_DOMAIN);
    SetNamedString(env, result, "category", K_HAMMING_LABEL_CATEGORY);
    SetNamedString(env, result, "unit", K_HAMMING_LABEL_UNIT);
    SetNamedString(env, result, "metric", derived.metricName);
    SetNamedString(env, result, "description", derived.description);
    SetNamedString(env, result, "note", K_HAMMING_CASE_NOTES[caseIndex]);
    SetNamedString(env, result, "tag", K_HAMMING_CASE_TAGS[caseIndex]);
    SetNamedUint32(env, result, "valueA", spec.valueA);
    SetNamedUint32(env, result, "valueB", spec.valueB);
    SetNamedInt32(env, result, "weightA", weightA);
    SetNamedInt32(env, result, "weightB", weightB);
    SetNamedInt32(env, result, "distance", distance);
    SetNamedInt32(env, result, "score", derived.score);
    SetNamedInt32(env, result, "weightBalance", derived.weightBalance);
    SetNamedBoolean(env, result, "weightsNonNegative", derived.weightsNonNegative);
    SetNamedBoolean(env, result, "distanceNonNegative", derived.distanceNonNegative);
    const bool passed = ValidateHammingOutcome(spec, weightA, weightB, distance);
    SetNamedBoolean(env, result, "passed", passed);
    NAPI_CALL(env, napi_set_named_property(env, result, "outputs", outputs));
    NAPI_CALL(env, napi_set_named_property(env, result, "series", series));
    return result;
}

// === Test Entry ===

static napi_value RunHammingCase(napi_env env, napi_callback_info info)
{
    void* callbackData = nullptr;
    size_t argc = K_ARGS_TWO;
    napi_value args[K_ARGS_TWO] = {nullptr};
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, args, nullptr, &callbackData));

    const size_t caseIndex = GetCaseIndex(callbackData);
    if (caseIndex >= K_HAMMING_CASE_COUNT) {
        napi_throw_error(env, nullptr, "invalid hamming case");
        return nullptr;
    }
    if (argc < K_ARGS_TWO) {
        napi_throw_type_error(env, nullptr, "two number arguments are required");
        return nullptr;
    }
    uint32_t valueA = 0;
    uint32_t valueB = 0;
    if (!ReadUint32(env, args[K_ARG_INDEX_FIRST], "valueA must be a number", &valueA)) {
        return nullptr;
    }
    if (!ReadUint32(env, args[K_ARG_INDEX_SECOND], "valueB must be a number", &valueB)) {
        return nullptr;
    }

    const HammingCaseSpec spec = GetHammingCaseSpec(caseIndex);
    const HammingDerived derived = DeriveHammingSummary(spec);
    const int32_t weightA = CountBits(valueA);
    const int32_t weightB = CountBits(valueB);
    const int32_t distance = HammingDistance(valueA, valueB);
    napi_value outputs = BuildHammingOutputs(env, valueA, valueB);
    napi_value series = BuildHammingSeries(env, valueA);
    return BuildHammingResult(env, spec, derived, caseIndex, weightA, weightB, distance, outputs, series);
}

}  // namespace

static napi_value InitHammingSuite(napi_env env, napi_value exports)
{
    std::vector<std::string> exportNames;
    std::vector<napi_property_descriptor> descriptors(K_HAMMING_CASE_COUNT);
    exportNames.reserve(K_HAMMING_CASE_COUNT);
    for (size_t caseIndex = 0; caseIndex < K_HAMMING_CASE_COUNT; caseIndex++) {
        exportNames.emplace_back(BuildIndexedName("testHammingCase", caseIndex + K_FIRST_CASE_NUMBER));
        descriptors[caseIndex] = napi_property_descriptor{exportNames.back().c_str(), nullptr, RunHammingCase,
            nullptr, nullptr, nullptr, napi_default,
            reinterpret_cast<void*>(static_cast<uintptr_t>(caseIndex))};
    }
    NAPI_CALL(env, napi_define_properties(env, exports, descriptors.size(), descriptors.data()));
    return exports;
}

static napi_module g_hammingSuiteModule = {
    .nm_version = K_MODULE_VERSION,
    .nm_flags = K_NO_MODULE_FLAGS,
    .nm_filename = nullptr,
    .nm_register_func = InitHammingSuite,
    .nm_modname = "hamming_suite",
    .nm_priv = nullptr,
};

extern "C" __attribute__((constructor)) void RegisterHammingSuiteModule(void)
{
    napi_module_register(&g_hammingSuiteModule);
}
