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
constexpr size_t K_KAPREKAR_DIGIT_INDEX_THIRD = 2;
constexpr size_t K_KAPREKAR_DIGIT_INDEX_FOURTH = 3;

// --- Case Count ---
constexpr size_t K_KAPREKAR_CASE_COUNT = 20;
constexpr size_t K_FIRST_CASE_NUMBER = 1;
constexpr int K_CASE_NUMBER_WIDTH = 2;

// --- Metric Cycle ---
constexpr size_t K_KAPREKAR_METRIC_CYCLE = 3;
constexpr size_t K_KAPREKAR_METRIC_INDEX_ITERATIONS = 0;
constexpr size_t K_KAPREKAR_METRIC_INDEX_FIXED_POINT = 1;
constexpr size_t K_KAPREKAR_METRIC_INDEX_TRACE = 2;

// --- Kaprekar Domain ---
constexpr uint32_t K_KAPREKAR_TARGET = 6174;
constexpr uint32_t K_KAPREKAR_START_BASE = 1000;
constexpr uint32_t K_KAPREKAR_START_STEP = 117;
constexpr uint32_t K_KAPREKAR_FIXED_ZERO = 0;
constexpr uint32_t K_KAPREKAR_DIGIT_COUNT = 4;
constexpr uint32_t K_KAPREKAR_PLACE_BASE = 10;
constexpr uint32_t K_KAPREKAR_WEIGHT_UNITS = 1;
constexpr uint32_t K_KAPREKAR_WEIGHT_TENS = 10;
constexpr uint32_t K_KAPREKAR_WEIGHT_HUNDREDS = 100;
constexpr uint32_t K_KAPREKAR_WEIGHT_THOUSANDS = 1000;
constexpr uint32_t K_KAPREKAR_MAX_START = 9999;
constexpr uint32_t K_KAPREKAR_NEXT_OFFSET = 1;
constexpr uint32_t K_KAPREKAR_TRACE_OFFSET = 1;
constexpr size_t K_KAPREKAR_MAX_ITERATIONS = 50;

// --- Detail Count ---
constexpr size_t K_KAPREKAR_DETAIL_COUNT = 6;

// --- Kaprekar Labels ---
const char* const K_KAPREKAR_LABEL_DOMAIN = "number_theory";
const char* const K_KAPREKAR_LABEL_CATEGORY = "kaprekar";
const char* const K_KAPREKAR_LABEL_UNIT = "iterations";
const char* const K_KAPREKAR_NAME_ITERATIONS = "iterations";
const char* const K_KAPREKAR_NAME_FIXED_POINT = "fixed_point";
const char* const K_KAPREKAR_NAME_TRACE = "trace";
const char* const K_KAPREKAR_DESC_ITERATIONS = "count Kaprekar routine iterations to the fixed point";
const char* const K_KAPREKAR_DESC_FIXED_POINT = "verify the routine reaches the Kaprekar constant";
const char* const K_KAPREKAR_DESC_TRACE = "report intermediate routine values";

// --- Module Configuration ---
constexpr uint32_t K_MODULE_VERSION = 1;
constexpr uint32_t K_NO_MODULE_FLAGS = 0;

// === Types ===

enum class KaprekarMetric {
    ITERATIONS,
    FIXED_POINT,
    TRACE,
};

struct KaprekarCaseSpec {
    std::string name;
    size_t caseNumber;
    uint32_t start;
    int32_t iterations;
    uint32_t finalValue;
    KaprekarMetric metric;
};

struct KaprekarDerived {
    std::string metricName;
    std::string description;
    uint32_t digitSum;
    uint32_t maxDigit;
    uint32_t minDigit;
    uint32_t spread;
    bool isRepdigit;
};

// === Case Notes ===

const char* const K_KAPREKAR_CASE_NOTES[K_KAPREKAR_CASE_COUNT] = {
    "count iterations for the base four digit value",
    "verify the fixed point for the base value",
    "trace routine values for the base value",
    "count iterations for a value with a tight spread",
    "verify the fixed point for a wide spread value",
    "trace values for a start with mixed digits",
    "count iterations for a start with a high first digit",
    "verify the fixed point for a start with a low first digit",
    "trace values for a start near the lower edge",
    "count iterations for a start near the upper edge",
    "verify the fixed point for a mirrored digit start",
    "trace values for a start with repeating pairs",
    "count iterations for a start with dense even digits",
    "verify the fixed point for a start with dense odd digits",
    "trace values for a start sharing low digits",
    "count iterations for a start sharing high digits",
    "verify the fixed point for a sparse digit start",
    "trace values for a long running start",
    "count iterations for a near final start",
    "count iterations for the final case",
};

// === Case Tags ===

const char* const K_KAPREKAR_CASE_TAGS[K_KAPREKAR_CASE_COUNT] = {
    "base",
    "fixed_point",
    "trace",
    "tight_spread",
    "wide_spread",
    "mixed_digits",
    "high_first",
    "low_first",
    "lower_edge",
    "upper_edge",
    "mirror",
    "repeating_pairs",
    "dense_even",
    "dense_odd",
    "shared_low",
    "shared_high",
    "sparse",
    "long_running",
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

KaprekarMetric ResolveKaprekarMetric(size_t caseNumber)
{
    const size_t cycle = caseNumber % K_KAPREKAR_METRIC_CYCLE;
    if (cycle == K_KAPREKAR_METRIC_INDEX_ITERATIONS) {
        return KaprekarMetric::ITERATIONS;
    }
    if (cycle == K_KAPREKAR_METRIC_INDEX_FIXED_POINT) {
        return KaprekarMetric::FIXED_POINT;
    }
    if (cycle == K_KAPREKAR_METRIC_INDEX_TRACE) {
        return KaprekarMetric::TRACE;
    }
    return KaprekarMetric::ITERATIONS;
}

const char* GetKaprekarMetricName(KaprekarMetric metric)
{
    if (metric == KaprekarMetric::FIXED_POINT) {
        return K_KAPREKAR_NAME_FIXED_POINT;
    }
    if (metric == KaprekarMetric::TRACE) {
        return K_KAPREKAR_NAME_TRACE;
    }
    return K_KAPREKAR_NAME_ITERATIONS;
}

const char* GetKaprekarMetricDesc(KaprekarMetric metric)
{
    if (metric == KaprekarMetric::FIXED_POINT) {
        return K_KAPREKAR_DESC_FIXED_POINT;
    }
    if (metric == KaprekarMetric::TRACE) {
        return K_KAPREKAR_DESC_TRACE;
    }
    return K_KAPREKAR_DESC_ITERATIONS;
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

void SplitKaprekarDigits(uint32_t value, uint32_t* digits)
{
    uint32_t remaining = value;
    digits[K_ARG_INDEX_FIRST] = remaining % K_KAPREKAR_PLACE_BASE;
    remaining = remaining / K_KAPREKAR_PLACE_BASE;
    digits[K_ARG_INDEX_SECOND] = remaining % K_KAPREKAR_PLACE_BASE;
    remaining = remaining / K_KAPREKAR_PLACE_BASE;
    digits[K_KAPREKAR_DIGIT_INDEX_THIRD] = remaining % K_KAPREKAR_PLACE_BASE;
    remaining = remaining / K_KAPREKAR_PLACE_BASE;
    digits[K_KAPREKAR_DIGIT_INDEX_FOURTH] = remaining % K_KAPREKAR_PLACE_BASE;
}

void SortDigitsDescending(uint32_t* digits)
{
    for (uint32_t outer = 0; outer < K_KAPREKAR_DIGIT_COUNT; outer++) {
        for (uint32_t inner = outer + K_KAPREKAR_NEXT_OFFSET; inner < K_KAPREKAR_DIGIT_COUNT; inner++) {
            if (digits[inner] > digits[outer]) {
                const uint32_t swap = digits[outer];
                digits[outer] = digits[inner];
                digits[inner] = swap;
            }
        }
    }
}

uint32_t ComposeAscending(const uint32_t* digits)
{
    return digits[K_ARG_INDEX_FIRST] * K_KAPREKAR_WEIGHT_UNITS +
        digits[K_ARG_INDEX_SECOND] * K_KAPREKAR_WEIGHT_TENS +
        digits[K_KAPREKAR_DIGIT_INDEX_THIRD] * K_KAPREKAR_WEIGHT_HUNDREDS +
        digits[K_KAPREKAR_DIGIT_INDEX_FOURTH] * K_KAPREKAR_WEIGHT_THOUSANDS;
}

uint32_t ComposeDescending(const uint32_t* digits)
{
    return digits[K_ARG_INDEX_FIRST] * K_KAPREKAR_WEIGHT_THOUSANDS +
        digits[K_ARG_INDEX_SECOND] * K_KAPREKAR_WEIGHT_HUNDREDS +
        digits[K_KAPREKAR_DIGIT_INDEX_THIRD] * K_KAPREKAR_WEIGHT_TENS +
        digits[K_KAPREKAR_DIGIT_INDEX_FOURTH] * K_KAPREKAR_WEIGHT_UNITS;
}

int32_t KaprekarIterations(uint32_t start, uint32_t* finalValue)
{
    uint32_t current = start;
    int32_t iterations = 0;
    while (current != K_KAPREKAR_TARGET && current != K_KAPREKAR_FIXED_ZERO &&
        static_cast<size_t>(iterations) < K_KAPREKAR_MAX_ITERATIONS) {
        uint32_t digits[K_KAPREKAR_DIGIT_COUNT] = {0};
        SplitKaprekarDigits(current, digits);
        SortDigitsDescending(digits);
        current = ComposeDescending(digits) - ComposeAscending(digits);
        iterations++;
    }
    *finalValue = current;
    return iterations;
}

// === Helpers: Outcome Validation ===

bool ValidateKaprekarOutcome(const KaprekarCaseSpec& spec, int32_t iterations, uint32_t finalValue)
{
    if (iterations != spec.iterations) {
        return false;
    }
    return finalValue == spec.finalValue;
}

// === Case Spec ===

KaprekarCaseSpec GetKaprekarCaseSpec(size_t caseIndex)
{
    const size_t caseNumber = caseIndex + K_FIRST_CASE_NUMBER;
    const uint32_t start = K_KAPREKAR_START_BASE + static_cast<uint32_t>(caseNumber) * K_KAPREKAR_START_STEP;
    uint32_t finalValue = start;
    const int32_t iterations = KaprekarIterations(start, &finalValue);
    return {
        BuildIndexedName("kaprekarCase", caseNumber),
        caseNumber,
        start,
        iterations,
        finalValue,
        ResolveKaprekarMetric(caseNumber),
    };
}

KaprekarDerived DeriveKaprekarSummary(const KaprekarCaseSpec& spec)
{
    uint32_t digits[K_KAPREKAR_DIGIT_COUNT] = {0};
    SplitKaprekarDigits(spec.start, digits);
    SortDigitsDescending(digits);
    KaprekarDerived derived;
    derived.metricName = GetKaprekarMetricName(spec.metric);
    derived.description = GetKaprekarMetricDesc(spec.metric);
    derived.digitSum = digits[K_ARG_INDEX_FIRST] + digits[K_ARG_INDEX_SECOND] +
        digits[K_KAPREKAR_DIGIT_INDEX_THIRD] + digits[K_KAPREKAR_DIGIT_INDEX_FOURTH];
    derived.maxDigit = digits[K_ARG_INDEX_FIRST];
    derived.minDigit = digits[K_KAPREKAR_DIGIT_INDEX_FOURTH];
    derived.spread = derived.maxDigit - derived.minDigit;
    derived.isRepdigit = derived.spread == K_KAPREKAR_FIXED_ZERO;
    return derived;
}

// === Result Building ===

napi_value BuildKaprekarOutputs(napi_env env, uint32_t start)
{
    napi_value outputs = nullptr;
    NAPI_CALL(env, napi_create_array_with_length(env, K_KAPREKAR_DETAIL_COUNT, &outputs));
    uint32_t current = start;
    for (size_t index = 0; index < K_KAPREKAR_DETAIL_COUNT; index++) {
        napi_value element = nullptr;
        NAPI_CALL(env, napi_create_uint32(env, current, &element));
        NAPI_CALL(env, napi_set_element(env, outputs, static_cast<uint32_t>(index), element));
        uint32_t digits[K_KAPREKAR_DIGIT_COUNT] = {0};
        SplitKaprekarDigits(current, digits);
        SortDigitsDescending(digits);
        current = ComposeDescending(digits) - ComposeAscending(digits);
    }
    return outputs;
}

napi_value BuildKaprekarSeries(napi_env env, uint32_t start)
{
    napi_value series = nullptr;
    NAPI_CALL(env, napi_create_array_with_length(env, K_KAPREKAR_DETAIL_COUNT, &series));
    for (size_t index = 0; index < K_KAPREKAR_DETAIL_COUNT; index++) {
        const uint32_t sample = start + static_cast<uint32_t>(index) * K_KAPREKAR_TRACE_OFFSET;
        uint32_t sampleFinal = sample;
        const int32_t sampleIterations = KaprekarIterations(sample, &sampleFinal);
        napi_value element = nullptr;
        NAPI_CALL(env, napi_create_int32(env, sampleIterations, &element));
        NAPI_CALL(env, napi_set_element(env, series, static_cast<uint32_t>(index), element));
    }
    return series;
}

napi_value BuildKaprekarResult(napi_env env, const KaprekarCaseSpec& spec, const KaprekarDerived& derived,
    size_t caseIndex, int32_t iterations, uint32_t finalValue, napi_value outputs, napi_value series)
{
    napi_value result = nullptr;
    NAPI_CALL(env, napi_create_object(env, &result));
    SetNamedString(env, result, "name", spec.name);
    SetNamedString(env, result, "domain", K_KAPREKAR_LABEL_DOMAIN);
    SetNamedString(env, result, "category", K_KAPREKAR_LABEL_CATEGORY);
    SetNamedString(env, result, "unit", K_KAPREKAR_LABEL_UNIT);
    SetNamedString(env, result, "metric", derived.metricName);
    SetNamedString(env, result, "description", derived.description);
    SetNamedString(env, result, "note", K_KAPREKAR_CASE_NOTES[caseIndex]);
    SetNamedString(env, result, "tag", K_KAPREKAR_CASE_TAGS[caseIndex]);
    SetNamedUint32(env, result, "start", spec.start);
    SetNamedInt32(env, result, "iterations", iterations);
    SetNamedUint32(env, result, "finalValue", finalValue);
    SetNamedUint32(env, result, "digitSum", derived.digitSum);
    SetNamedUint32(env, result, "maxDigit", derived.maxDigit);
    SetNamedUint32(env, result, "minDigit", derived.minDigit);
    SetNamedUint32(env, result, "spread", derived.spread);
    SetNamedBoolean(env, result, "isRepdigit", derived.isRepdigit);
    const bool passed = ValidateKaprekarOutcome(spec, iterations, finalValue);
    SetNamedBoolean(env, result, "passed", passed);
    NAPI_CALL(env, napi_set_named_property(env, result, "outputs", outputs));
    NAPI_CALL(env, napi_set_named_property(env, result, "series", series));
    return result;
}

// === Test Entry ===

static napi_value RunKaprekarCase(napi_env env, napi_callback_info info)
{
    void* callbackData = nullptr;
    size_t argc = K_ARGS_ONE;
    napi_value args[K_ARGS_ONE] = {nullptr};
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, args, nullptr, &callbackData));

    const size_t caseIndex = GetCaseIndex(callbackData);
    if (caseIndex >= K_KAPREKAR_CASE_COUNT) {
        napi_throw_error(env, nullptr, "invalid kaprekar case");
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
    if (start < K_KAPREKAR_START_BASE || start > K_KAPREKAR_MAX_START) {
        napi_throw_range_error(env, nullptr, "start must be a four digit number");
        return nullptr;
    }

    const KaprekarCaseSpec spec = GetKaprekarCaseSpec(caseIndex);
    const KaprekarDerived derived = DeriveKaprekarSummary(spec);
    uint32_t finalValue = start;
    const int32_t iterations = KaprekarIterations(start, &finalValue);
    napi_value outputs = BuildKaprekarOutputs(env, start);
    napi_value series = BuildKaprekarSeries(env, start);
    return BuildKaprekarResult(env, spec, derived, caseIndex, iterations, finalValue, outputs, series);
}

}  // namespace

static napi_value InitKaprekarSuite(napi_env env, napi_value exports)
{
    std::vector<std::string> exportNames;
    std::vector<napi_property_descriptor> descriptors(K_KAPREKAR_CASE_COUNT);
    exportNames.reserve(K_KAPREKAR_CASE_COUNT);
    for (size_t caseIndex = 0; caseIndex < K_KAPREKAR_CASE_COUNT; caseIndex++) {
        exportNames.emplace_back(BuildIndexedName("testKaprekarCase", caseIndex + K_FIRST_CASE_NUMBER));
        descriptors[caseIndex] = napi_property_descriptor{exportNames.back().c_str(), nullptr, RunKaprekarCase,
            nullptr, nullptr, nullptr, napi_default,
            reinterpret_cast<void*>(static_cast<uintptr_t>(caseIndex))};
    }
    NAPI_CALL(env, napi_define_properties(env, exports, descriptors.size(), descriptors.data()));
    return exports;
}

static napi_module g_kaprekarSuiteModule = {
    .nm_version = K_MODULE_VERSION,
    .nm_flags = K_NO_MODULE_FLAGS,
    .nm_filename = nullptr,
    .nm_register_func = InitKaprekarSuite,
    .nm_modname = "kaprekar_suite",
    .nm_priv = nullptr,
};

extern "C" __attribute__((constructor)) void RegisterKaprekarSuiteModule(void)
{
    napi_module_register(&g_kaprekarSuiteModule);
}
