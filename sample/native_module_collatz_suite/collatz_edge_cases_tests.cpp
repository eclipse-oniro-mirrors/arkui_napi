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
constexpr size_t K_COLLATZ_EDGE_CASE_COUNT = 20;
constexpr size_t K_FIRST_CASE_NUMBER = 1;
constexpr int K_CASE_NUMBER_WIDTH = 2;

// --- Metric Cycle ---
constexpr size_t K_COLLATZ_EDGE_METRIC_CYCLE = 4;
constexpr size_t K_COLLATZ_EDGE_METRIC_INDEX_TERMINAL = 0;
constexpr size_t K_COLLATZ_EDGE_METRIC_INDEX_POWER = 1;
constexpr size_t K_COLLATZ_EDGE_METRIC_INDEX_LONG = 2;
constexpr size_t K_COLLATZ_EDGE_METRIC_INDEX_MIXED = 3;

// --- Collatz Edge Domain ---
constexpr uint32_t K_COLLATZ_EDGE_TERMINAL = 1;
constexpr uint32_t K_COLLATZ_EDGE_POWER_BASE = 1024;
constexpr size_t K_COLLATZ_EDGE_POWER_SPAN = 5;
constexpr uint32_t K_COLLATZ_EDGE_LONG_BASE = 27;
constexpr uint32_t K_COLLATZ_EDGE_LONG_STEP = 4;
constexpr uint32_t K_COLLATZ_EDGE_MIXED_BASE = 5;
constexpr uint32_t K_COLLATZ_EDGE_MIXED_STEP = 7;
constexpr uint32_t K_COLLATZ_EDGE_EVEN_DIVISOR = 2;
constexpr uint32_t K_COLLATZ_EDGE_ODD_MULTIPLIER = 3;
constexpr uint32_t K_COLLATZ_EDGE_ODD_OFFSET = 1;
constexpr uint32_t K_COLLATZ_EDGE_REMAINDER_EVEN = 0;
constexpr uint32_t K_COLLATZ_EDGE_TRACE_OFFSET = 1;
constexpr size_t K_COLLATZ_EDGE_MAX_STEPS = 512;

// --- Detail Count ---
constexpr size_t K_COLLATZ_EDGE_DETAIL_COUNT = 8;

// --- Collatz Edge Labels ---
const char* const K_COLLATZ_EDGE_LABEL_DOMAIN = "number_theory";
const char* const K_COLLATZ_EDGE_LABEL_CATEGORY = "collatz_edge";
const char* const K_COLLATZ_EDGE_LABEL_UNIT = "steps";
const char* const K_COLLATZ_EDGE_NAME_TERMINAL = "terminal";
const char* const K_COLLATZ_EDGE_NAME_POWER = "power_of_two";
const char* const K_COLLATZ_EDGE_NAME_LONG = "long_tail";
const char* const K_COLLATZ_EDGE_NAME_MIXED = "mixed_start";
const char* const K_COLLATZ_EDGE_DESC_TERMINAL = "run the sequence starting from the terminal value";
const char* const K_COLLATZ_EDGE_DESC_POWER = "run a power of two that halves to the terminal";
const char* const K_COLLATZ_EDGE_DESC_LONG = "run a famous long running start value";
const char* const K_COLLATZ_EDGE_DESC_MIXED = "run a start mixing odd and even steps";

// --- Module Configuration ---
constexpr uint32_t K_MODULE_VERSION = 1;
constexpr uint32_t K_NO_MODULE_FLAGS = 0;

// === Types ===

enum class CollatzEdgeMetric {
    TERMINAL,
    POWER_OF_TWO,
    LONG_TAIL,
    MIXED_START,
};

struct CollatzEdgeCaseSpec {
    std::string name;
    size_t caseNumber;
    uint32_t start;
    int32_t steps;
    uint32_t peak;
    CollatzEdgeMetric metric;
};

struct CollatzEdgeDerived {
    std::string metricName;
    std::string description;
    uint32_t halfStart;
    bool isPowerOfTwo;
    bool isEvenStart;
    bool reachedTerminal;
};

// === Case Notes ===

const char* const K_COLLATZ_EDGE_CASE_NOTES[K_COLLATZ_EDGE_CASE_COUNT] = {
    "run the sequence from the terminal value itself",
    "run a power of two start that halves to the terminal",
    "run the famous long running start with a high peak",
    "run a mixed parity start near the small edge",
    "count steps for the terminal value boundary",
    "count steps for a doubled power of two",
    "track the peak of a long running odd start",
    "track the peak of a mixed start with a wide climb",
    "trace terms starting from the terminal value",
    "trace terms of a power of two collapsing to the terminal",
    "trace terms of a long running start that dips first",
    "trace terms of a mixed start with alternating parity",
    "count steps for a start sharing low bits",
    "count steps for a start sharing high bits",
    "track the peak of a start near the power boundary",
    "trace terms of a start that climbs before halving",
    "count steps for a dense odd start pattern",
    "count steps for a sparse even start pattern",
    "track the peak of a mirrored start pattern",
    "count steps for the final edge case start",
};

// === Case Tags ===

const char* const K_COLLATZ_EDGE_CASE_TAGS[K_COLLATZ_EDGE_CASE_COUNT] = {
    "terminal",
    "power_of_two",
    "long_tail",
    "mixed",
    "terminal_boundary",
    "doubled_power",
    "long_peak",
    "wide_climb",
    "trace_terminal",
    "trace_power",
    "trace_dip",
    "trace_alternating",
    "shared_low",
    "shared_high",
    "power_boundary",
    "climb_first",
    "dense_odd",
    "sparse_even",
    "mirror",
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

CollatzEdgeMetric ResolveCollatzEdgeMetric(size_t caseNumber)
{
    const size_t cycle = caseNumber % K_COLLATZ_EDGE_METRIC_CYCLE;
    if (cycle == K_COLLATZ_EDGE_METRIC_INDEX_TERMINAL) {
        return CollatzEdgeMetric::TERMINAL;
    }
    if (cycle == K_COLLATZ_EDGE_METRIC_INDEX_POWER) {
        return CollatzEdgeMetric::POWER_OF_TWO;
    }
    if (cycle == K_COLLATZ_EDGE_METRIC_INDEX_LONG) {
        return CollatzEdgeMetric::LONG_TAIL;
    }
    if (cycle == K_COLLATZ_EDGE_METRIC_INDEX_MIXED) {
        return CollatzEdgeMetric::MIXED_START;
    }
    return CollatzEdgeMetric::MIXED_START;
}

const char* GetCollatzEdgeMetricName(CollatzEdgeMetric metric)
{
    if (metric == CollatzEdgeMetric::TERMINAL) {
        return K_COLLATZ_EDGE_NAME_TERMINAL;
    }
    if (metric == CollatzEdgeMetric::POWER_OF_TWO) {
        return K_COLLATZ_EDGE_NAME_POWER;
    }
    if (metric == CollatzEdgeMetric::LONG_TAIL) {
        return K_COLLATZ_EDGE_NAME_LONG;
    }
    return K_COLLATZ_EDGE_NAME_MIXED;
}

const char* GetCollatzEdgeMetricDesc(CollatzEdgeMetric metric)
{
    if (metric == CollatzEdgeMetric::TERMINAL) {
        return K_COLLATZ_EDGE_DESC_TERMINAL;
    }
    if (metric == CollatzEdgeMetric::POWER_OF_TWO) {
        return K_COLLATZ_EDGE_DESC_POWER;
    }
    if (metric == CollatzEdgeMetric::LONG_TAIL) {
        return K_COLLATZ_EDGE_DESC_LONG;
    }
    return K_COLLATZ_EDGE_DESC_MIXED;
}

uint32_t ResolveCollatzEdgeStart(size_t caseNumber)
{
    const size_t cycle = caseNumber % K_COLLATZ_EDGE_METRIC_CYCLE;
    if (cycle == K_COLLATZ_EDGE_METRIC_INDEX_TERMINAL) {
        return K_COLLATZ_EDGE_TERMINAL;
    }
    if (cycle == K_COLLATZ_EDGE_METRIC_INDEX_POWER) {
        const uint32_t span = static_cast<uint32_t>((caseNumber - K_FIRST_CASE_NUMBER) % K_COLLATZ_EDGE_POWER_SPAN);
        return K_COLLATZ_EDGE_POWER_BASE << span;
    }
    if (cycle == K_COLLATZ_EDGE_METRIC_INDEX_LONG) {
        return K_COLLATZ_EDGE_LONG_BASE + static_cast<uint32_t>(caseNumber) * K_COLLATZ_EDGE_LONG_STEP;
    }
    return K_COLLATZ_EDGE_MIXED_BASE + static_cast<uint32_t>(caseNumber) * K_COLLATZ_EDGE_MIXED_STEP;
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

uint32_t CollatzEdgeStepValue(uint32_t value, bool* isEven)
{
    *isEven = value % K_COLLATZ_EDGE_EVEN_DIVISOR == K_COLLATZ_EDGE_REMAINDER_EVEN;
    if (*isEven) {
        return value / K_COLLATZ_EDGE_EVEN_DIVISOR;
    }
    return value * K_COLLATZ_EDGE_ODD_MULTIPLIER + K_COLLATZ_EDGE_ODD_OFFSET;
}

int32_t CountCollatzEdgeSteps(uint32_t start, uint32_t* peak)
{
    uint32_t current = start;
    uint32_t highest = start;
    int32_t steps = 0;
    while (current > K_COLLATZ_EDGE_TERMINAL && static_cast<size_t>(steps) < K_COLLATZ_EDGE_MAX_STEPS) {
        bool isEven = false;
        current = CollatzEdgeStepValue(current, &isEven);
        if (current > highest) {
            highest = current;
        }
        steps++;
    }
    *peak = highest;
    return steps;
}

bool IsPowerOfTwo(uint32_t value)
{
    return value != 0 && (value & (value - 1)) == 0;
}

// === Helpers: Outcome Validation ===

bool ValidateCollatzEdgeOutcome(const CollatzEdgeCaseSpec& spec, int32_t steps, uint32_t peak)
{
    if (steps != spec.steps) {
        return false;
    }
    return peak == spec.peak;
}

// === Case Spec ===

CollatzEdgeCaseSpec GetCollatzEdgeCaseSpec(size_t caseIndex)
{
    const size_t caseNumber = caseIndex + K_FIRST_CASE_NUMBER;
    const uint32_t start = ResolveCollatzEdgeStart(caseNumber);
    uint32_t peak = start;
    const int32_t steps = CountCollatzEdgeSteps(start, &peak);
    return {
        BuildIndexedName("collatzEdgeCase", caseNumber),
        caseNumber,
        start,
        steps,
        peak,
        ResolveCollatzEdgeMetric(caseNumber),
    };
}

CollatzEdgeDerived DeriveCollatzEdgeSummary(const CollatzEdgeCaseSpec& spec)
{
    CollatzEdgeDerived derived;
    derived.metricName = GetCollatzEdgeMetricName(spec.metric);
    derived.description = GetCollatzEdgeMetricDesc(spec.metric);
    derived.halfStart = spec.start / K_COLLATZ_EDGE_EVEN_DIVISOR;
    derived.isPowerOfTwo = IsPowerOfTwo(spec.start);
    derived.isEvenStart = spec.start % K_COLLATZ_EDGE_EVEN_DIVISOR == K_COLLATZ_EDGE_REMAINDER_EVEN;
    derived.reachedTerminal = spec.steps < static_cast<int32_t>(K_COLLATZ_EDGE_MAX_STEPS);
    return derived;
}

// === Result Building ===

napi_value BuildCollatzEdgeOutputs(napi_env env, uint32_t start)
{
    napi_value outputs = nullptr;
    NAPI_CALL(env, napi_create_array_with_length(env, K_COLLATZ_EDGE_DETAIL_COUNT, &outputs));
    uint32_t current = start;
    for (size_t index = 0; index < K_COLLATZ_EDGE_DETAIL_COUNT; index++) {
        napi_value element = nullptr;
        NAPI_CALL(env, napi_create_uint32(env, current, &element));
        NAPI_CALL(env, napi_set_element(env, outputs, static_cast<uint32_t>(index), element));
        bool isEven = false;
        current = CollatzEdgeStepValue(current, &isEven);
    }
    return outputs;
}

napi_value BuildCollatzEdgeSeries(napi_env env, uint32_t start)
{
    napi_value series = nullptr;
    NAPI_CALL(env, napi_create_array_with_length(env, K_COLLATZ_EDGE_DETAIL_COUNT, &series));
    for (size_t index = 0; index < K_COLLATZ_EDGE_DETAIL_COUNT; index++) {
        const uint32_t sample = start + static_cast<uint32_t>(index) * K_COLLATZ_EDGE_TRACE_OFFSET;
        uint32_t samplePeak = sample;
        const int32_t sampleSteps = CountCollatzEdgeSteps(sample, &samplePeak);
        napi_value element = nullptr;
        NAPI_CALL(env, napi_create_int32(env, sampleSteps, &element));
        NAPI_CALL(env, napi_set_element(env, series, static_cast<uint32_t>(index), element));
    }
    return series;
}

napi_value BuildCollatzEdgeResult(napi_env env, const CollatzEdgeCaseSpec& spec, const CollatzEdgeDerived& derived,
    size_t caseIndex, int32_t steps, uint32_t peak, napi_value outputs, napi_value series)
{
    napi_value result = nullptr;
    NAPI_CALL(env, napi_create_object(env, &result));
    SetNamedString(env, result, "name", spec.name);
    SetNamedString(env, result, "domain", K_COLLATZ_EDGE_LABEL_DOMAIN);
    SetNamedString(env, result, "category", K_COLLATZ_EDGE_LABEL_CATEGORY);
    SetNamedString(env, result, "unit", K_COLLATZ_EDGE_LABEL_UNIT);
    SetNamedString(env, result, "metric", derived.metricName);
    SetNamedString(env, result, "description", derived.description);
    SetNamedString(env, result, "note", K_COLLATZ_EDGE_CASE_NOTES[caseIndex]);
    SetNamedString(env, result, "tag", K_COLLATZ_EDGE_CASE_TAGS[caseIndex]);
    SetNamedUint32(env, result, "start", spec.start);
    SetNamedInt32(env, result, "steps", steps);
    SetNamedUint32(env, result, "peak", peak);
    SetNamedUint32(env, result, "halfStart", derived.halfStart);
    SetNamedBoolean(env, result, "isPowerOfTwo", derived.isPowerOfTwo);
    SetNamedBoolean(env, result, "isEvenStart", derived.isEvenStart);
    SetNamedBoolean(env, result, "reachedTerminal", derived.reachedTerminal);
    const bool passed = ValidateCollatzEdgeOutcome(spec, steps, peak);
    SetNamedBoolean(env, result, "passed", passed);
    NAPI_CALL(env, napi_set_named_property(env, result, "outputs", outputs));
    NAPI_CALL(env, napi_set_named_property(env, result, "series", series));
    return result;
}

// === Test Entry ===

static napi_value RunCollatzEdgeCase(napi_env env, napi_callback_info info)
{
    void* callbackData = nullptr;
    size_t argc = K_ARGS_ONE;
    napi_value args[K_ARGS_ONE] = {nullptr};
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, args, nullptr, &callbackData));

    const size_t caseIndex = GetCaseIndex(callbackData);
    if (caseIndex >= K_COLLATZ_EDGE_CASE_COUNT) {
        napi_throw_error(env, nullptr, "invalid collatz edge case");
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
    if (start < K_COLLATZ_EDGE_TERMINAL) {
        napi_throw_range_error(env, nullptr, "start must be at least one");
        return nullptr;
    }

    const CollatzEdgeCaseSpec spec = GetCollatzEdgeCaseSpec(caseIndex);
    const CollatzEdgeDerived derived = DeriveCollatzEdgeSummary(spec);
    uint32_t peak = start;
    const int32_t steps = CountCollatzEdgeSteps(start, &peak);
    napi_value outputs = BuildCollatzEdgeOutputs(env, start);
    napi_value series = BuildCollatzEdgeSeries(env, start);
    return BuildCollatzEdgeResult(env, spec, derived, caseIndex, steps, peak, outputs, series);
}

}  // namespace

static napi_value InitCollatzEdgeSuite(napi_env env, napi_value exports)
{
    std::vector<std::string> exportNames;
    std::vector<napi_property_descriptor> descriptors(K_COLLATZ_EDGE_CASE_COUNT);
    exportNames.reserve(K_COLLATZ_EDGE_CASE_COUNT);
    for (size_t caseIndex = 0; caseIndex < K_COLLATZ_EDGE_CASE_COUNT; caseIndex++) {
        exportNames.emplace_back(BuildIndexedName("testCollatzEdgeCase", caseIndex + K_FIRST_CASE_NUMBER));
        descriptors[caseIndex] = napi_property_descriptor{exportNames.back().c_str(), nullptr, RunCollatzEdgeCase,
            nullptr, nullptr, nullptr, napi_default,
            reinterpret_cast<void*>(static_cast<uintptr_t>(caseIndex))};
    }
    NAPI_CALL(env, napi_define_properties(env, exports, descriptors.size(), descriptors.data()));
    return exports;
}

static napi_module g_collatzEdgeSuiteModule = {
    .nm_version = K_MODULE_VERSION,
    .nm_flags = K_NO_MODULE_FLAGS,
    .nm_filename = nullptr,
    .nm_register_func = InitCollatzEdgeSuite,
    .nm_modname = "collatz_edge_suite",
    .nm_priv = nullptr,
};

extern "C" __attribute__((constructor)) void RegisterCollatzEdgeSuiteModule(void)
{
    napi_module_register(&g_collatzEdgeSuiteModule);
}
