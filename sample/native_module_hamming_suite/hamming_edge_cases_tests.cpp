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
constexpr size_t K_HAMMING_EDGE_CASE_COUNT = 20;
constexpr size_t K_FIRST_CASE_NUMBER = 1;
constexpr int K_CASE_NUMBER_WIDTH = 2;

// --- Metric Cycle ---
constexpr size_t K_HAMMING_EDGE_METRIC_CYCLE = 4;
constexpr size_t K_HAMMING_EDGE_METRIC_INDEX_ZERO = 0;
constexpr size_t K_HAMMING_EDGE_METRIC_INDEX_ONES = 1;
constexpr size_t K_HAMMING_EDGE_METRIC_INDEX_HIGH = 2;
constexpr size_t K_HAMMING_EDGE_METRIC_INDEX_MIXED = 3;

// --- Hamming Edge Domain ---
constexpr uint32_t K_HAMMING_EDGE_VALUE_STEP = 37;
constexpr uint32_t K_HAMMING_EDGE_ONES_PATTERN = 4294967295;
constexpr uint32_t K_HAMMING_EDGE_HIGH_BIT = 2147483648;
constexpr uint32_t K_HAMMING_EDGE_SINGLE_BIT = 1;
constexpr uint32_t K_HAMMING_EDGE_FLIP_MASK = 255;
constexpr uint32_t K_HAMMING_EDGE_BIT_MASK = 1;
constexpr uint32_t K_HAMMING_EDGE_BIT_SHIFT_UNIT = 1;
constexpr int32_t K_HAMMING_EDGE_PAIR_SCALE = 2;

// --- Detail Count ---
constexpr size_t K_HAMMING_EDGE_DETAIL_COUNT = 8;

// --- Hamming Edge Labels ---
const char* const K_HAMMING_EDGE_LABEL_DOMAIN = "bitwise";
const char* const K_HAMMING_EDGE_LABEL_CATEGORY = "hamming_edge";
const char* const K_HAMMING_EDGE_LABEL_UNIT = "bits";
const char* const K_HAMMING_EDGE_NAME_ZERO = "zero_value";
const char* const K_HAMMING_EDGE_NAME_ONES = "all_ones";
const char* const K_HAMMING_EDGE_NAME_HIGH = "high_bit";
const char* const K_HAMMING_EDGE_NAME_MIXED = "mixed_bits";
const char* const K_HAMMING_EDGE_DESC_ZERO = "measure the weight of an all zero pattern";
const char* const K_HAMMING_EDGE_DESC_ONES = "measure the weight of an all ones pattern";
const char* const K_HAMMING_EDGE_DESC_HIGH = "measure a pattern holding only the highest bit";
const char* const K_HAMMING_EDGE_DESC_MIXED = "measure a pattern combining low and high bits";

// --- Module Configuration ---
constexpr uint32_t K_MODULE_VERSION = 1;
constexpr uint32_t K_NO_MODULE_FLAGS = 0;

// === Types ===

enum class HammingEdgeMetric {
    ZERO_VALUE,
    ALL_ONES,
    HIGH_BIT,
    MIXED_BITS,
};

struct HammingEdgeCaseSpec {
    std::string name;
    size_t caseNumber;
    uint32_t valueA;
    uint32_t valueB;
    int32_t weightA;
    int32_t weightB;
    int32_t distance;
    HammingEdgeMetric metric;
};

struct HammingEdgeDerived {
    std::string metricName;
    std::string description;
    int32_t score;
    int32_t weightBalance;
    bool weightsNonNegative;
    bool distanceNonNegative;
};

// === Case Notes ===

const char* const K_HAMMING_EDGE_CASE_NOTES[K_HAMMING_EDGE_CASE_COUNT] = {
    "weight of the zero pattern against a flipped mask",
    "weight of the all ones pattern with a low flip",
    "weight of the lone highest bit value",
    "weight of a mixed pattern crossing byte edges",
    "distance between zero and the flip mask",
    "distance between the all ones pattern and its flip",
    "distance from the high bit value to its flip",
    "distance for a mixed pattern after a single shift",
    "weight pairs sampled from the zero boundary",
    "weight pairs sampled from the ones boundary",
    "distance of mirrored high bit patterns",
    "distance between alternating bit patterns",
    "weight focus on the upper byte of the value",
    "weight focus on the lower byte of the value",
    "distance between shared low bit patterns",
    "distance between shared high bit patterns",
    "weight for the dense low nibble pattern",
    "weight for the sparse high nibble pattern",
    "distance from the mixed pattern to its flip",
    "distance summary for the final edge case",
};

// === Case Tags ===

const char* const K_HAMMING_EDGE_CASE_TAGS[K_HAMMING_EDGE_CASE_COUNT] = {
    "zero",
    "all_ones",
    "high_bit",
    "mixed",
    "flip_zero",
    "flip_ones",
    "flip_high",
    "shifted",
    "zero_boundary",
    "ones_boundary",
    "mirror",
    "alternating",
    "upper_byte",
    "lower_byte",
    "shared_low",
    "shared_high",
    "dense_nibble",
    "sparse_nibble",
    "flip_mixed",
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

HammingEdgeMetric ResolveHammingEdgeMetric(size_t caseNumber)
{
    const size_t cycle = caseNumber % K_HAMMING_EDGE_METRIC_CYCLE;
    if (cycle == K_HAMMING_EDGE_METRIC_INDEX_ZERO) {
        return HammingEdgeMetric::ZERO_VALUE;
    }
    if (cycle == K_HAMMING_EDGE_METRIC_INDEX_ONES) {
        return HammingEdgeMetric::ALL_ONES;
    }
    if (cycle == K_HAMMING_EDGE_METRIC_INDEX_HIGH) {
        return HammingEdgeMetric::HIGH_BIT;
    }
    if (cycle == K_HAMMING_EDGE_METRIC_INDEX_MIXED) {
        return HammingEdgeMetric::MIXED_BITS;
    }
    return HammingEdgeMetric::MIXED_BITS;
}

const char* GetHammingEdgeMetricName(HammingEdgeMetric metric)
{
    if (metric == HammingEdgeMetric::ZERO_VALUE) {
        return K_HAMMING_EDGE_NAME_ZERO;
    }
    if (metric == HammingEdgeMetric::ALL_ONES) {
        return K_HAMMING_EDGE_NAME_ONES;
    }
    if (metric == HammingEdgeMetric::HIGH_BIT) {
        return K_HAMMING_EDGE_NAME_HIGH;
    }
    return K_HAMMING_EDGE_NAME_MIXED;
}

const char* GetHammingEdgeMetricDesc(HammingEdgeMetric metric)
{
    if (metric == HammingEdgeMetric::ZERO_VALUE) {
        return K_HAMMING_EDGE_DESC_ZERO;
    }
    if (metric == HammingEdgeMetric::ALL_ONES) {
        return K_HAMMING_EDGE_DESC_ONES;
    }
    if (metric == HammingEdgeMetric::HIGH_BIT) {
        return K_HAMMING_EDGE_DESC_HIGH;
    }
    return K_HAMMING_EDGE_DESC_MIXED;
}

uint32_t ResolveHammingEdgeValue(size_t caseNumber)
{
    const size_t cycle = caseNumber % K_HAMMING_EDGE_METRIC_CYCLE;
    if (cycle == K_HAMMING_EDGE_METRIC_INDEX_ZERO) {
        return 0;
    }
    if (cycle == K_HAMMING_EDGE_METRIC_INDEX_ONES) {
        return K_HAMMING_EDGE_ONES_PATTERN;
    }
    if (cycle == K_HAMMING_EDGE_METRIC_INDEX_HIGH) {
        return K_HAMMING_EDGE_HIGH_BIT;
    }
    return K_HAMMING_EDGE_VALUE_STEP * static_cast<uint32_t>(caseNumber) + K_HAMMING_EDGE_SINGLE_BIT;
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
        count += static_cast<int32_t>(remaining & K_HAMMING_EDGE_BIT_MASK);
        remaining = remaining >> K_HAMMING_EDGE_BIT_SHIFT_UNIT;
    }
    return count;
}

int32_t HammingDistance(uint32_t valueA, uint32_t valueB)
{
    return CountBits(valueA ^ valueB);
}

// === Helpers: Outcome Validation ===

bool ValidateHammingEdgeOutcome(const HammingEdgeCaseSpec& spec, int32_t weightA, int32_t weightB, int32_t distance)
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

HammingEdgeCaseSpec GetHammingEdgeCaseSpec(size_t caseIndex)
{
    const size_t caseNumber = caseIndex + K_FIRST_CASE_NUMBER;
    const uint32_t valueA = ResolveHammingEdgeValue(caseNumber);
    const uint32_t valueB = valueA ^ K_HAMMING_EDGE_FLIP_MASK;
    return {
        BuildIndexedName("hammingEdgeCase", caseNumber),
        caseNumber,
        valueA,
        valueB,
        CountBits(valueA),
        CountBits(valueB),
        HammingDistance(valueA, valueB),
        ResolveHammingEdgeMetric(caseNumber),
    };
}

HammingEdgeDerived DeriveHammingEdgeSummary(const HammingEdgeCaseSpec& spec)
{
    HammingEdgeDerived derived;
    derived.metricName = GetHammingEdgeMetricName(spec.metric);
    derived.description = GetHammingEdgeMetricDesc(spec.metric);
    derived.score = spec.weightA + spec.weightB + spec.distance;
    derived.weightBalance = spec.weightA - spec.weightB;
    derived.weightsNonNegative = spec.weightA >= 0 && spec.weightB >= 0;
    derived.distanceNonNegative = spec.distance >= 0;
    return derived;
}

// === Result Building ===

napi_value BuildHammingEdgeOutputs(napi_env env, uint32_t valueA, uint32_t valueB)
{
    napi_value outputs = nullptr;
    NAPI_CALL(env, napi_create_array_with_length(env, K_HAMMING_EDGE_DETAIL_COUNT, &outputs));
    for (size_t index = 0; index < K_HAMMING_EDGE_DETAIL_COUNT; index++) {
        const uint32_t bitA = (valueA >> index) & K_HAMMING_EDGE_BIT_MASK;
        const uint32_t bitB = (valueB >> index) & K_HAMMING_EDGE_BIT_MASK;
        const int32_t bitPair = static_cast<int32_t>(bitA + bitB * K_HAMMING_EDGE_PAIR_SCALE);
        napi_value element = nullptr;
        NAPI_CALL(env, napi_create_int32(env, bitPair, &element));
        NAPI_CALL(env, napi_set_element(env, outputs, static_cast<uint32_t>(index), element));
    }
    return outputs;
}

napi_value BuildHammingEdgeSeries(napi_env env, uint32_t valueA)
{
    napi_value series = nullptr;
    NAPI_CALL(env, napi_create_array_with_length(env, K_HAMMING_EDGE_DETAIL_COUNT, &series));
    for (size_t index = 0; index < K_HAMMING_EDGE_DETAIL_COUNT; index++) {
        const uint32_t shifted = valueA >> (index * K_HAMMING_EDGE_PAIR_SCALE);
        const int32_t weight = CountBits(shifted);
        napi_value element = nullptr;
        NAPI_CALL(env, napi_create_int32(env, weight, &element));
        NAPI_CALL(env, napi_set_element(env, series, static_cast<uint32_t>(index), element));
    }
    return series;
}

napi_value BuildHammingEdgeResult(napi_env env, const HammingEdgeCaseSpec& spec, const HammingEdgeDerived& derived,
    size_t caseIndex, int32_t weightA, int32_t weightB, int32_t distance, napi_value outputs, napi_value series)
{
    napi_value result = nullptr;
    NAPI_CALL(env, napi_create_object(env, &result));
    SetNamedString(env, result, "name", spec.name);
    SetNamedString(env, result, "domain", K_HAMMING_EDGE_LABEL_DOMAIN);
    SetNamedString(env, result, "category", K_HAMMING_EDGE_LABEL_CATEGORY);
    SetNamedString(env, result, "unit", K_HAMMING_EDGE_LABEL_UNIT);
    SetNamedString(env, result, "metric", derived.metricName);
    SetNamedString(env, result, "description", derived.description);
    SetNamedString(env, result, "note", K_HAMMING_EDGE_CASE_NOTES[caseIndex]);
    SetNamedString(env, result, "tag", K_HAMMING_EDGE_CASE_TAGS[caseIndex]);
    SetNamedUint32(env, result, "valueA", spec.valueA);
    SetNamedUint32(env, result, "valueB", spec.valueB);
    SetNamedInt32(env, result, "weightA", weightA);
    SetNamedInt32(env, result, "weightB", weightB);
    SetNamedInt32(env, result, "distance", distance);
    SetNamedInt32(env, result, "score", derived.score);
    SetNamedInt32(env, result, "weightBalance", derived.weightBalance);
    SetNamedBoolean(env, result, "weightsNonNegative", derived.weightsNonNegative);
    SetNamedBoolean(env, result, "distanceNonNegative", derived.distanceNonNegative);
    const bool passed = ValidateHammingEdgeOutcome(spec, weightA, weightB, distance);
    SetNamedBoolean(env, result, "passed", passed);
    NAPI_CALL(env, napi_set_named_property(env, result, "outputs", outputs));
    NAPI_CALL(env, napi_set_named_property(env, result, "series", series));
    return result;
}

// === Test Entry ===

static napi_value RunHammingEdgeCase(napi_env env, napi_callback_info info)
{
    void* callbackData = nullptr;
    size_t argc = K_ARGS_TWO;
    napi_value args[K_ARGS_TWO] = {nullptr};
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, args, nullptr, &callbackData));

    const size_t caseIndex = GetCaseIndex(callbackData);
    if (caseIndex >= K_HAMMING_EDGE_CASE_COUNT) {
        napi_throw_error(env, nullptr, "invalid hamming edge case");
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

    const HammingEdgeCaseSpec spec = GetHammingEdgeCaseSpec(caseIndex);
    const HammingEdgeDerived derived = DeriveHammingEdgeSummary(spec);
    const int32_t weightA = CountBits(valueA);
    const int32_t weightB = CountBits(valueB);
    const int32_t distance = HammingDistance(valueA, valueB);
    napi_value outputs = BuildHammingEdgeOutputs(env, valueA, valueB);
    napi_value series = BuildHammingEdgeSeries(env, valueA);
    return BuildHammingEdgeResult(env, spec, derived, caseIndex, weightA, weightB, distance, outputs, series);
}

}  // namespace

static napi_value InitHammingEdgeSuite(napi_env env, napi_value exports)
{
    std::vector<std::string> exportNames;
    std::vector<napi_property_descriptor> descriptors(K_HAMMING_EDGE_CASE_COUNT);
    exportNames.reserve(K_HAMMING_EDGE_CASE_COUNT);
    for (size_t caseIndex = 0; caseIndex < K_HAMMING_EDGE_CASE_COUNT; caseIndex++) {
        exportNames.emplace_back(BuildIndexedName("testHammingEdgeCase", caseIndex + K_FIRST_CASE_NUMBER));
        descriptors[caseIndex] = napi_property_descriptor{exportNames.back().c_str(), nullptr, RunHammingEdgeCase,
            nullptr, nullptr, nullptr, napi_default,
            reinterpret_cast<void*>(static_cast<uintptr_t>(caseIndex))};
    }
    NAPI_CALL(env, napi_define_properties(env, exports, descriptors.size(), descriptors.data()));
    return exports;
}

static napi_module g_hammingEdgeSuiteModule = {
    .nm_version = K_MODULE_VERSION,
    .nm_flags = K_NO_MODULE_FLAGS,
    .nm_filename = nullptr,
    .nm_register_func = InitHammingEdgeSuite,
    .nm_modname = "hamming_edge_suite",
    .nm_priv = nullptr,
};

extern "C" __attribute__((constructor)) void RegisterHammingEdgeSuiteModule(void)
{
    napi_module_register(&g_hammingEdgeSuiteModule);
}
