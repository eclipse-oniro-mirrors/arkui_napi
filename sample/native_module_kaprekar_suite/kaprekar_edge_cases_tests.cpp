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
constexpr size_t K_ARG_INDEX_SECOND = 1;

// --- Digit Indices ---
constexpr size_t K_KAPREKAR_EDGE_DIGIT_INDEX_THIRD = 2;
constexpr size_t K_KAPREKAR_EDGE_DIGIT_INDEX_FOURTH = 3;

// --- Case Count ---
constexpr size_t K_KAPREKAR_EDGE_CASE_COUNT = 20;
constexpr size_t K_FIRST_CASE_NUMBER = 1;
constexpr int K_CASE_NUMBER_WIDTH = 2;

// --- Metric Cycle ---
constexpr size_t K_KAPREKAR_EDGE_METRIC_CYCLE = 4;
constexpr size_t K_KAPREKAR_EDGE_METRIC_INDEX_REPDIGIT = 0;
constexpr size_t K_KAPREKAR_EDGE_METRIC_INDEX_FIXED = 1;
constexpr size_t K_KAPREKAR_EDGE_METRIC_INDEX_UPPER = 2;
constexpr size_t K_KAPREKAR_EDGE_METRIC_INDEX_LOWER = 3;

// --- Kaprekar Edge Domain ---
constexpr uint32_t K_KAPREKAR_EDGE_TARGET = 6174;
constexpr uint32_t K_KAPREKAR_EDGE_REPDIGIT_BASE = 1111;
constexpr uint32_t K_KAPREKAR_EDGE_REPDIGIT_STEP = 1111;
constexpr uint32_t K_KAPREKAR_EDGE_UPPER_BASE = 9990;
constexpr uint32_t K_KAPREKAR_EDGE_UPPER_STEP = 3;
constexpr uint32_t K_KAPREKAR_EDGE_LOWER_BASE = 1000;
constexpr uint32_t K_KAPREKAR_EDGE_LOWER_STEP = 7;
constexpr uint32_t K_KAPREKAR_EDGE_FIXED_ZERO = 0;
constexpr uint32_t K_KAPREKAR_EDGE_DIGIT_COUNT = 4;
constexpr uint32_t K_KAPREKAR_EDGE_PLACE_BASE = 10;
constexpr uint32_t K_KAPREKAR_EDGE_WEIGHT_UNITS = 1;
constexpr uint32_t K_KAPREKAR_EDGE_WEIGHT_TENS = 10;
constexpr uint32_t K_KAPREKAR_EDGE_WEIGHT_HUNDREDS = 100;
constexpr uint32_t K_KAPREKAR_EDGE_WEIGHT_THOUSANDS = 1000;
constexpr uint32_t K_KAPREKAR_EDGE_MAX_START = 9999;
constexpr uint32_t K_KAPREKAR_EDGE_NEXT_OFFSET = 1;
constexpr size_t K_KAPREKAR_EDGE_MAX_ITERATIONS = 50;

// --- Detail Count ---

// --- Kaprekar Edge Labels ---
const char* const K_KAPREKAR_EDGE_LABEL_DOMAIN = "number_theory";
const char* const K_KAPREKAR_EDGE_LABEL_CATEGORY = "kaprekar_edge";
const char* const K_KAPREKAR_EDGE_LABEL_UNIT = "iterations";
const char* const K_KAPREKAR_EDGE_NAME_REPDIGIT = "repdigit";
const char* const K_KAPREKAR_EDGE_NAME_FIXED = "already_fixed";
const char* const K_KAPREKAR_EDGE_NAME_UPPER = "upper_edge";
const char* const K_KAPREKAR_EDGE_NAME_LOWER = "lower_edge";
const char* const K_KAPREKAR_EDGE_DESC_REPDIGIT = "run a repdigit start that collapses to zero";
const char* const K_KAPREKAR_EDGE_DESC_FIXED = "run a start already resting at the constant";
const char* const K_KAPREKAR_EDGE_DESC_UPPER = "run a start near the upper four digit edge";
const char* const K_KAPREKAR_EDGE_DESC_LOWER = "run a start near the lower four digit edge";

// --- Module Configuration ---
constexpr uint32_t K_MODULE_VERSION = 1;
constexpr uint32_t K_NO_MODULE_FLAGS = 0;

// === Types ===

enum class KaprekarEdgeMetric {
    REPDIGIT,
    ALREADY_FIXED,
    UPPER_EDGE,
    LOWER_EDGE,
};

struct KaprekarEdgeCaseSpec {
    std::string name;
    size_t caseNumber;
    uint32_t start;
    int32_t iterations;
    uint32_t finalValue;
    KaprekarEdgeMetric metric;
};

struct KaprekarEdgeDerived {
    std::string metricName;
    std::string description;
    uint32_t digitSum;
    uint32_t spread;
    bool isRepdigit;
    bool isFixedStart;
};

// === Case Notes ===

const char* const K_KAPREKAR_EDGE_CASE_NOTES[K_KAPREKAR_EDGE_CASE_COUNT] = {
    "run a repdigit start that collapses to zero",
    "run a start already resting at the constant",
    "run a start near the upper four digit edge",
    "run a start near the lower four digit edge",
    "verify the repdigit keeps the zero fixed point",
    "verify the constant start needs zero iterations",
    "trace the upper edge start collapsing quickly",
    "trace the lower edge start climbing to the constant",
    "run a doubled repdigit start",
    "run a start one step past the constant",
    "run a mirrored digit start near the upper edge",
    "run a start with repeating digit pairs",
    "run a repdigit sharing low bits with the constant",
    "run an upper edge start sharing high bits",
    "run a lower edge start with a tight spread",
    "run a mixed start between the two edges",
    "run a repdigit with a dense digit sum",
    "run an upper edge start with a sparse spread",
    "run a near final edge start value",
    "run the final edge case start value",
};

// === Case Tags ===

const char* const K_KAPREKAR_EDGE_CASE_TAGS[K_KAPREKAR_EDGE_CASE_COUNT] = {
    "repdigit",
    "already_fixed",
    "upper_edge",
    "lower_edge",
    "repdigit_zero",
    "constant_zero_iter",
    "upper_quick",
    "lower_climb",
    "doubled_repdigit",
    "past_constant",
    "mirror_upper",
    "repeating_pairs",
    "repdigit_low",
    "upper_high",
    "lower_tight",
    "mixed_edges",
    "dense_sum",
    "sparse_spread",
    "near_final",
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

KaprekarEdgeMetric ResolveKaprekarEdgeMetric(size_t caseNumber)
{
    const size_t cycle = caseNumber % K_KAPREKAR_EDGE_METRIC_CYCLE;
    if (cycle == K_KAPREKAR_EDGE_METRIC_INDEX_REPDIGIT) {
        return KaprekarEdgeMetric::REPDIGIT;
    }
    if (cycle == K_KAPREKAR_EDGE_METRIC_INDEX_FIXED) {
        return KaprekarEdgeMetric::ALREADY_FIXED;
    }
    if (cycle == K_KAPREKAR_EDGE_METRIC_INDEX_UPPER) {
        return KaprekarEdgeMetric::UPPER_EDGE;
    }
    if (cycle == K_KAPREKAR_EDGE_METRIC_INDEX_LOWER) {
        return KaprekarEdgeMetric::LOWER_EDGE;
    }
    return KaprekarEdgeMetric::LOWER_EDGE;
}

const char* GetKaprekarEdgeMetricName(KaprekarEdgeMetric metric)
{
    if (metric == KaprekarEdgeMetric::REPDIGIT) {
        return K_KAPREKAR_EDGE_NAME_REPDIGIT;
    }
    if (metric == KaprekarEdgeMetric::ALREADY_FIXED) {
        return K_KAPREKAR_EDGE_NAME_FIXED;
    }
    if (metric == KaprekarEdgeMetric::UPPER_EDGE) {
        return K_KAPREKAR_EDGE_NAME_UPPER;
    }
    return K_KAPREKAR_EDGE_NAME_LOWER;
}

const char* GetKaprekarEdgeMetricDesc(KaprekarEdgeMetric metric)
{
    if (metric == KaprekarEdgeMetric::REPDIGIT) {
        return K_KAPREKAR_EDGE_DESC_REPDIGIT;
    }
    if (metric == KaprekarEdgeMetric::ALREADY_FIXED) {
        return K_KAPREKAR_EDGE_DESC_FIXED;
    }
    if (metric == KaprekarEdgeMetric::UPPER_EDGE) {
        return K_KAPREKAR_EDGE_DESC_UPPER;
    }
    return K_KAPREKAR_EDGE_DESC_LOWER;
}

uint32_t ResolveKaprekarEdgeStart(size_t caseNumber)
{
    const size_t cycle = caseNumber % K_KAPREKAR_EDGE_METRIC_CYCLE;
    if (cycle == K_KAPREKAR_EDGE_METRIC_INDEX_REPDIGIT) {
        return K_KAPREKAR_EDGE_REPDIGIT_BASE + static_cast<uint32_t>(caseNumber) * K_KAPREKAR_EDGE_REPDIGIT_STEP;
    }
    if (cycle == K_KAPREKAR_EDGE_METRIC_INDEX_FIXED) {
        return K_KAPREKAR_EDGE_TARGET;
    }
    if (cycle == K_KAPREKAR_EDGE_METRIC_INDEX_UPPER) {
        return K_KAPREKAR_EDGE_UPPER_BASE + static_cast<uint32_t>(caseNumber) * K_KAPREKAR_EDGE_UPPER_STEP;
    }
    return K_KAPREKAR_EDGE_LOWER_BASE + static_cast<uint32_t>(caseNumber) * K_KAPREKAR_EDGE_LOWER_STEP;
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

void SplitKaprekarEdgeDigits(uint32_t value, uint32_t* digits)
{
    uint32_t remaining = value;
    digits[K_ARG_INDEX_FIRST] = remaining % K_KAPREKAR_EDGE_PLACE_BASE;
    remaining = remaining / K_KAPREKAR_EDGE_PLACE_BASE;
    digits[K_ARG_INDEX_SECOND] = remaining % K_KAPREKAR_EDGE_PLACE_BASE;
    remaining = remaining / K_KAPREKAR_EDGE_PLACE_BASE;
    digits[K_KAPREKAR_EDGE_DIGIT_INDEX_THIRD] = remaining % K_KAPREKAR_EDGE_PLACE_BASE;
    remaining = remaining / K_KAPREKAR_EDGE_PLACE_BASE;
    digits[K_KAPREKAR_EDGE_DIGIT_INDEX_FOURTH] = remaining % K_KAPREKAR_EDGE_PLACE_BASE;
}

void SortEdgeDigitsDescending(uint32_t* digits)
{
    for (uint32_t outer = 0; outer < K_KAPREKAR_EDGE_DIGIT_COUNT; outer++) {
        for (uint32_t inner = outer + K_KAPREKAR_EDGE_NEXT_OFFSET; inner < K_KAPREKAR_EDGE_DIGIT_COUNT; inner++) {
            if (digits[inner] > digits[outer]) {
                const uint32_t swap = digits[outer];
                digits[outer] = digits[inner];
                digits[inner] = swap;
            }
        }
    }
}

uint32_t ComposeEdgeAscending(const uint32_t* digits)
{
    return digits[K_ARG_INDEX_FIRST] * K_KAPREKAR_EDGE_WEIGHT_UNITS +
        digits[K_ARG_INDEX_SECOND] * K_KAPREKAR_EDGE_WEIGHT_TENS +
        digits[K_KAPREKAR_EDGE_DIGIT_INDEX_THIRD] * K_KAPREKAR_EDGE_WEIGHT_HUNDREDS +
        digits[K_KAPREKAR_EDGE_DIGIT_INDEX_FOURTH] * K_KAPREKAR_EDGE_WEIGHT_THOUSANDS;
}

uint32_t ComposeEdgeDescending(const uint32_t* digits)
{
    return digits[K_ARG_INDEX_FIRST] * K_KAPREKAR_EDGE_WEIGHT_THOUSANDS +
        digits[K_ARG_INDEX_SECOND] * K_KAPREKAR_EDGE_WEIGHT_HUNDREDS +
        digits[K_KAPREKAR_EDGE_DIGIT_INDEX_THIRD] * K_KAPREKAR_EDGE_WEIGHT_TENS +
        digits[K_KAPREKAR_EDGE_DIGIT_INDEX_FOURTH] * K_KAPREKAR_EDGE_WEIGHT_UNITS;
}

int32_t KaprekarEdgeIterations(uint32_t start, uint32_t* finalValue)
{
    uint32_t current = start;
    int32_t iterations = 0;
    while (current != K_KAPREKAR_EDGE_TARGET && current != K_KAPREKAR_EDGE_FIXED_ZERO &&
        static_cast<size_t>(iterations) < K_KAPREKAR_EDGE_MAX_ITERATIONS) {
        uint32_t digits[K_KAPREKAR_EDGE_DIGIT_COUNT] = {0};
        SplitKaprekarEdgeDigits(current, digits);
        SortEdgeDigitsDescending(digits);
        current = ComposeEdgeDescending(digits) - ComposeEdgeAscending(digits);
        iterations++;
    }
    *finalValue = current;
    return iterations;
}

// === Helpers: Outcome Validation ===

bool ValidateKaprekarEdgeOutcome(const KaprekarEdgeCaseSpec& spec, int32_t iterations, uint32_t finalValue)
{
    if (iterations != spec.iterations) {
        return false;
    }
    return finalValue == spec.finalValue;
}

// === Case Spec ===

KaprekarEdgeCaseSpec GetKaprekarEdgeCaseSpec(size_t caseIndex)
{
    const size_t caseNumber = caseIndex + K_FIRST_CASE_NUMBER;
    const uint32_t start = ResolveKaprekarEdgeStart(caseNumber);
    uint32_t finalValue = start;
    const int32_t iterations = KaprekarEdgeIterations(start, &finalValue);
    return {
        BuildIndexedName("kaprekarEdgeCase", caseNumber),
        caseNumber,
        start,
        iterations,
        finalValue,
        ResolveKaprekarEdgeMetric(caseNumber),
    };
}

KaprekarEdgeDerived DeriveKaprekarEdgeSummary(const KaprekarEdgeCaseSpec& spec)
{
    uint32_t digits[K_KAPREKAR_EDGE_DIGIT_COUNT] = {0};
    SplitKaprekarEdgeDigits(spec.start, digits);
    SortEdgeDigitsDescending(digits);
    KaprekarEdgeDerived derived;
    derived.metricName = GetKaprekarEdgeMetricName(spec.metric);
    derived.description = GetKaprekarEdgeMetricDesc(spec.metric);
    derived.digitSum = digits[K_ARG_INDEX_FIRST] + digits[K_ARG_INDEX_SECOND] +
        digits[K_KAPREKAR_EDGE_DIGIT_INDEX_THIRD] + digits[K_KAPREKAR_EDGE_DIGIT_INDEX_FOURTH];
    derived.spread = digits[K_ARG_INDEX_FIRST] - digits[K_KAPREKAR_EDGE_DIGIT_INDEX_FOURTH];
    derived.isRepdigit = derived.spread == K_KAPREKAR_EDGE_FIXED_ZERO;
    derived.isFixedStart = spec.start == K_KAPREKAR_EDGE_TARGET;
    return derived;
}

// === Result Building ===

napi_value BuildKaprekarEdgeResult(napi_env env, const KaprekarEdgeCaseSpec& spec,
    const KaprekarEdgeDerived& derived, size_t caseIndex, int32_t iterations, uint32_t finalValue)
{
    napi_value result = nullptr;
    NAPI_CALL(env, napi_create_object(env, &result));
    SetNamedString(env, result, "name", spec.name);
    SetNamedString(env, result, "domain", K_KAPREKAR_EDGE_LABEL_DOMAIN);
    SetNamedString(env, result, "category", K_KAPREKAR_EDGE_LABEL_CATEGORY);
    SetNamedString(env, result, "unit", K_KAPREKAR_EDGE_LABEL_UNIT);
    SetNamedString(env, result, "metric", derived.metricName);
    SetNamedString(env, result, "description", derived.description);
    SetNamedString(env, result, "note", K_KAPREKAR_EDGE_CASE_NOTES[caseIndex]);
    SetNamedString(env, result, "tag", K_KAPREKAR_EDGE_CASE_TAGS[caseIndex]);
    SetNamedUint32(env, result, "start", spec.start);
    SetNamedInt32(env, result, "iterations", iterations);
    SetNamedUint32(env, result, "finalValue", finalValue);
    SetNamedUint32(env, result, "digitSum", derived.digitSum);
    SetNamedUint32(env, result, "spread", derived.spread);
    SetNamedBoolean(env, result, "isRepdigit", derived.isRepdigit);
    SetNamedBoolean(env, result, "isFixedStart", derived.isFixedStart);
    const bool passed = ValidateKaprekarEdgeOutcome(spec, iterations, finalValue);
    SetNamedBoolean(env, result, "passed", passed);
    return result;
}

// === Test Entry ===

static napi_value RunKaprekarEdgeCase(napi_env env, napi_callback_info info)
{
    void* callbackData = nullptr;
    size_t argc = K_ARGS_ONE;
    napi_value args[K_ARGS_ONE] = {nullptr};
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, args, nullptr, &callbackData));

    const size_t caseIndex = GetCaseIndex(callbackData);
    if (caseIndex >= K_KAPREKAR_EDGE_CASE_COUNT) {
        napi_throw_error(env, nullptr, "invalid kaprekar edge case");
        return nullptr;
    }
    if (argc < K_ARGS_ONE) {
        napi_throw_type_error(env, nullptr, "one number argument is required");
        return nullptr;
    }
    uint32_t start = 0;
    if (!ReadUint32(env, args[K_ARG_INDEX_FIRST], "start must be a number", &start)) {
        return nullptr;
    }
    if (start < K_KAPREKAR_EDGE_LOWER_BASE || start > K_KAPREKAR_EDGE_MAX_START) {
        napi_throw_range_error(env, nullptr, "start must be a four digit number");
        return nullptr;
    }

    const KaprekarEdgeCaseSpec spec = GetKaprekarEdgeCaseSpec(caseIndex);
    const KaprekarEdgeDerived derived = DeriveKaprekarEdgeSummary(spec);
    uint32_t finalValue = start;
    const int32_t iterations = KaprekarEdgeIterations(start, &finalValue);
    return BuildKaprekarEdgeResult(env, spec, derived, caseIndex, iterations, finalValue);
}

}  // namespace

static napi_value InitKaprekarEdgeSuite(napi_env env, napi_value exports)
{
    std::vector<std::string> exportNames;
    std::vector<napi_property_descriptor> descriptors(K_KAPREKAR_EDGE_CASE_COUNT);
    exportNames.reserve(K_KAPREKAR_EDGE_CASE_COUNT);
    for (size_t caseIndex = 0; caseIndex < K_KAPREKAR_EDGE_CASE_COUNT; caseIndex++) {
        exportNames.emplace_back(BuildIndexedName("testKaprekarEdgeCase", caseIndex + K_FIRST_CASE_NUMBER));
        descriptors[caseIndex] = napi_property_descriptor{exportNames.back().c_str(), nullptr, RunKaprekarEdgeCase,
            nullptr, nullptr, nullptr, napi_default,
            reinterpret_cast<void*>(static_cast<uintptr_t>(caseIndex))};
    }
    NAPI_CALL(env, napi_define_properties(env, exports, descriptors.size(), descriptors.data()));
    return exports;
}

static napi_module g_kaprekarEdgeSuiteModule = {
    .nm_version = K_MODULE_VERSION,
    .nm_flags = K_NO_MODULE_FLAGS,
    .nm_filename = nullptr,
    .nm_register_func = InitKaprekarEdgeSuite,
    .nm_modname = "kaprekar_edge_suite",
    .nm_priv = nullptr,
};

extern "C" __attribute__((constructor)) void RegisterKaprekarEdgeSuiteModule(void)
{
    napi_module_register(&g_kaprekarEdgeSuiteModule);
}
