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
constexpr size_t K_COLLATZ_CASE_COUNT = 20;
constexpr size_t K_FIRST_CASE_NUMBER = 1;
constexpr int K_CASE_NUMBER_WIDTH = 2;

// --- Metric Cycle ---
constexpr size_t K_COLLATZ_METRIC_CYCLE = 3;
constexpr size_t K_COLLATZ_METRIC_INDEX_STEPS = 0;
constexpr size_t K_COLLATZ_METRIC_INDEX_PEAK = 1;
constexpr size_t K_COLLATZ_METRIC_INDEX_TRACE = 2;

// --- Collatz Domain ---
constexpr uint32_t K_COLLATZ_START_BASE = 6;
constexpr uint32_t K_COLLATZ_START_STEP = 5;
constexpr uint32_t K_COLLATZ_EVEN_DIVISOR = 2;
constexpr uint32_t K_COLLATZ_ODD_MULTIPLIER = 3;
constexpr uint32_t K_COLLATZ_ODD_OFFSET = 1;
constexpr uint32_t K_COLLATZ_TERMINAL = 1;
constexpr uint32_t K_COLLATZ_REMAINDER_EVEN = 0;
constexpr uint32_t K_COLLATZ_TRACE_OFFSET = 1;
constexpr size_t K_COLLATZ_MAX_STEPS = 512;

// --- Detail Count ---
constexpr size_t K_COLLATZ_DETAIL_COUNT = 8;

// --- Collatz Labels ---
const char* const K_COLLATZ_LABEL_DOMAIN = "number_theory";
const char* const K_COLLATZ_LABEL_CATEGORY = "collatz";
const char* const K_COLLATZ_LABEL_UNIT = "steps";
const char* const K_COLLATZ_NAME_STEPS = "steps";
const char* const K_COLLATZ_NAME_PEAK = "peak";
const char* const K_COLLATZ_NAME_TRACE = "trace";
const char* const K_COLLATZ_DESC_STEPS = "count iterations until the sequence reaches one";
const char* const K_COLLATZ_DESC_PEAK = "track the highest value reached by the sequence";
const char* const K_COLLATZ_DESC_TRACE = "report the first terms of the sequence";

// --- Module Configuration ---
constexpr uint32_t K_MODULE_VERSION = 1;
constexpr uint32_t K_NO_MODULE_FLAGS = 0;

// === Types ===

enum class CollatzMetric {
    STEPS,
    PEAK,
    TRACE,
};

struct CollatzCaseSpec {
    std::string name;
    size_t caseNumber;
    uint32_t start;
    int32_t steps;
    uint32_t peak;
    CollatzMetric metric;
};

struct CollatzDerived {
    std::string metricName;
    std::string description;
    uint32_t halfStart;
    uint32_t tripledStart;
    bool isEvenStart;
    bool reachedTerminal;
};

// === Case Notes ===

const char* const K_COLLATZ_CASE_NOTES[K_COLLATZ_CASE_COUNT] = {
    "count steps for the base starting value",
    "track the peak of the base sequence",
    "trace the first terms of the base value",
    "count steps for an even starting value",
    "track the peak of an odd starting value",
    "trace terms of a doubled start value",
    "count steps for a start with a long tail",
    "track the peak of a start with a wide climb",
    "trace terms of a start that dips first",
    "count steps for a start near the small edge",
    "track the peak of a start with a high climb",
    "trace terms of a start with alternating parity",
    "count steps for a start sharing low bits",
    "track the peak of a start sharing high bits",
    "trace terms of a mixed pattern start",
    "count steps for a dense step start",
    "track the peak of a sparse step start",
    "trace terms of a mirrored pattern start",
    "count steps for a long running start",
    "count steps for the final case",
};

// === Case Tags ===

const char* const K_COLLATZ_CASE_TAGS[K_COLLATZ_CASE_COUNT] = {
    "base",
    "peak",
    "trace",
    "even_start",
    "odd_start",
    "doubled",
    "long_tail",
    "wide_climb",
    "dipping",
    "small_edge",
    "high_climb",
    "alternating",
    "shared_low",
    "shared_high",
    "mixed",
    "dense",
    "sparse",
    "mirror",
    "long_running",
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

CollatzMetric ResolveCollatzMetric(size_t caseNumber)
{
    const size_t cycle = caseNumber % K_COLLATZ_METRIC_CYCLE;
    if (cycle == K_COLLATZ_METRIC_INDEX_STEPS) {
        return CollatzMetric::STEPS;
    }
    if (cycle == K_COLLATZ_METRIC_INDEX_PEAK) {
        return CollatzMetric::PEAK;
    }
    if (cycle == K_COLLATZ_METRIC_INDEX_TRACE) {
        return CollatzMetric::TRACE;
    }
    return CollatzMetric::STEPS;
}

const char* GetCollatzMetricName(CollatzMetric metric)
{
    if (metric == CollatzMetric::PEAK) {
        return K_COLLATZ_NAME_PEAK;
    }
    if (metric == CollatzMetric::TRACE) {
        return K_COLLATZ_NAME_TRACE;
    }
    return K_COLLATZ_NAME_STEPS;
}

const char* GetCollatzMetricDesc(CollatzMetric metric)
{
    if (metric == CollatzMetric::PEAK) {
        return K_COLLATZ_DESC_PEAK;
    }
    if (metric == CollatzMetric::TRACE) {
        return K_COLLATZ_DESC_TRACE;
    }
    return K_COLLATZ_DESC_STEPS;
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

uint32_t CollatzStepValue(uint32_t value, bool* isEven)
{
    *isEven = value % K_COLLATZ_EVEN_DIVISOR == K_COLLATZ_REMAINDER_EVEN;
    if (*isEven) {
        return value / K_COLLATZ_EVEN_DIVISOR;
    }
    return value * K_COLLATZ_ODD_MULTIPLIER + K_COLLATZ_ODD_OFFSET;
}

int32_t CountCollatzSteps(uint32_t start, uint32_t* peak)
{
    uint32_t current = start;
    uint32_t highest = start;
    int32_t steps = 0;
    while (current > K_COLLATZ_TERMINAL && static_cast<size_t>(steps) < K_COLLATZ_MAX_STEPS) {
        bool isEven = false;
        current = CollatzStepValue(current, &isEven);
        if (current > highest) {
            highest = current;
        }
        steps++;
    }
    *peak = highest;
    return steps;
}

// === Helpers: Outcome Validation ===

bool ValidateCollatzOutcome(const CollatzCaseSpec& spec, int32_t steps, uint32_t peak)
{
    if (steps != spec.steps) {
        return false;
    }
    return peak == spec.peak;
}

// === Case Spec ===

CollatzCaseSpec GetCollatzCaseSpec(size_t caseIndex)
{
    const size_t caseNumber = caseIndex + K_FIRST_CASE_NUMBER;
    const uint32_t start = K_COLLATZ_START_BASE + static_cast<uint32_t>(caseNumber) * K_COLLATZ_START_STEP;
    uint32_t peak = start;
    const int32_t steps = CountCollatzSteps(start, &peak);
    return {
        BuildIndexedName("collatzCase", caseNumber),
        caseNumber,
        start,
        steps,
        peak,
        ResolveCollatzMetric(caseNumber),
    };
}

CollatzDerived DeriveCollatzSummary(const CollatzCaseSpec& spec)
{
    CollatzDerived derived;
    derived.metricName = GetCollatzMetricName(spec.metric);
    derived.description = GetCollatzMetricDesc(spec.metric);
    derived.halfStart = spec.start / K_COLLATZ_EVEN_DIVISOR;
    derived.tripledStart = spec.start * K_COLLATZ_ODD_MULTIPLIER;
    derived.isEvenStart = spec.start % K_COLLATZ_EVEN_DIVISOR == K_COLLATZ_REMAINDER_EVEN;
    derived.reachedTerminal = spec.steps < static_cast<int32_t>(K_COLLATZ_MAX_STEPS);
    return derived;
}

// === Result Building ===

napi_value BuildCollatzOutputs(napi_env env, uint32_t start)
{
    napi_value outputs = nullptr;
    NAPI_CALL(env, napi_create_array_with_length(env, K_COLLATZ_DETAIL_COUNT, &outputs));
    uint32_t current = start;
    for (size_t index = 0; index < K_COLLATZ_DETAIL_COUNT; index++) {
        napi_value element = nullptr;
        NAPI_CALL(env, napi_create_uint32(env, current, &element));
        NAPI_CALL(env, napi_set_element(env, outputs, static_cast<uint32_t>(index), element));
        bool isEven = false;
        current = CollatzStepValue(current, &isEven);
    }
    return outputs;
}

napi_value BuildCollatzSeries(napi_env env, uint32_t start)
{
    napi_value series = nullptr;
    NAPI_CALL(env, napi_create_array_with_length(env, K_COLLATZ_DETAIL_COUNT, &series));
    for (size_t index = 0; index < K_COLLATZ_DETAIL_COUNT; index++) {
        const uint32_t sample = start + static_cast<uint32_t>(index) * K_COLLATZ_TRACE_OFFSET;
        uint32_t samplePeak = sample;
        const int32_t sampleSteps = CountCollatzSteps(sample, &samplePeak);
        napi_value element = nullptr;
        NAPI_CALL(env, napi_create_int32(env, sampleSteps, &element));
        NAPI_CALL(env, napi_set_element(env, series, static_cast<uint32_t>(index), element));
    }
    return series;
}

napi_value BuildCollatzResult(napi_env env, const CollatzCaseSpec& spec, const CollatzDerived& derived,
    size_t caseIndex, int32_t steps, uint32_t peak, napi_value outputs, napi_value series)
{
    napi_value result = nullptr;
    NAPI_CALL(env, napi_create_object(env, &result));
    SetNamedString(env, result, "name", spec.name);
    SetNamedString(env, result, "domain", K_COLLATZ_LABEL_DOMAIN);
    SetNamedString(env, result, "category", K_COLLATZ_LABEL_CATEGORY);
    SetNamedString(env, result, "unit", K_COLLATZ_LABEL_UNIT);
    SetNamedString(env, result, "metric", derived.metricName);
    SetNamedString(env, result, "description", derived.description);
    SetNamedString(env, result, "note", K_COLLATZ_CASE_NOTES[caseIndex]);
    SetNamedString(env, result, "tag", K_COLLATZ_CASE_TAGS[caseIndex]);
    SetNamedUint32(env, result, "start", spec.start);
    SetNamedInt32(env, result, "steps", steps);
    SetNamedUint32(env, result, "peak", peak);
    SetNamedUint32(env, result, "halfStart", derived.halfStart);
    SetNamedUint32(env, result, "tripledStart", derived.tripledStart);
    SetNamedBoolean(env, result, "isEvenStart", derived.isEvenStart);
    SetNamedBoolean(env, result, "reachedTerminal", derived.reachedTerminal);
    const bool passed = ValidateCollatzOutcome(spec, steps, peak);
    SetNamedBoolean(env, result, "passed", passed);
    NAPI_CALL(env, napi_set_named_property(env, result, "outputs", outputs));
    NAPI_CALL(env, napi_set_named_property(env, result, "series", series));
    return result;
}

// === Test Entry ===

static napi_value RunCollatzCase(napi_env env, napi_callback_info info)
{
    void* callbackData = nullptr;
    size_t argc = K_ARGS_ONE;
    napi_value args[K_ARGS_ONE] = {nullptr};
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, args, nullptr, &callbackData));

    const size_t caseIndex = GetCaseIndex(callbackData);
    if (caseIndex >= K_COLLATZ_CASE_COUNT) {
        napi_throw_error(env, nullptr, "invalid collatz case");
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
    if (start < K_COLLATZ_TERMINAL) {
        napi_throw_range_error(env, nullptr, "start must be at least one");
        return nullptr;
    }

    const CollatzCaseSpec spec = GetCollatzCaseSpec(caseIndex);
    const CollatzDerived derived = DeriveCollatzSummary(spec);
    uint32_t peak = start;
    const int32_t steps = CountCollatzSteps(start, &peak);
    napi_value outputs = BuildCollatzOutputs(env, start);
    napi_value series = BuildCollatzSeries(env, start);
    return BuildCollatzResult(env, spec, derived, caseIndex, steps, peak, outputs, series);
}

}  // namespace

static napi_value InitCollatzSuite(napi_env env, napi_value exports)
{
    std::vector<std::string> exportNames;
    std::vector<napi_property_descriptor> descriptors(K_COLLATZ_CASE_COUNT);
    exportNames.reserve(K_COLLATZ_CASE_COUNT);
    for (size_t caseIndex = 0; caseIndex < K_COLLATZ_CASE_COUNT; caseIndex++) {
        exportNames.emplace_back(BuildIndexedName("testCollatzCase", caseIndex + K_FIRST_CASE_NUMBER));
        descriptors[caseIndex] = napi_property_descriptor{exportNames.back().c_str(), nullptr, RunCollatzCase,
            nullptr, nullptr, nullptr, napi_default,
            reinterpret_cast<void*>(static_cast<uintptr_t>(caseIndex))};
    }
    NAPI_CALL(env, napi_define_properties(env, exports, descriptors.size(), descriptors.data()));
    return exports;
}

static napi_module g_collatzSuiteModule = {
    .nm_version = K_MODULE_VERSION,
    .nm_flags = K_NO_MODULE_FLAGS,
    .nm_filename = nullptr,
    .nm_register_func = InitCollatzSuite,
    .nm_modname = "collatz_suite",
    .nm_priv = nullptr,
};

extern "C" __attribute__((constructor)) void RegisterCollatzSuiteModule(void)
{
    napi_module_register(&g_collatzSuiteModule);
}
