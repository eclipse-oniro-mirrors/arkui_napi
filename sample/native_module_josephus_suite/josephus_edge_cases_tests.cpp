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
constexpr size_t K_JOSEPHUS_EDGE_CASE_COUNT = 20;
constexpr size_t K_FIRST_CASE_NUMBER = 1;
constexpr int K_CASE_NUMBER_WIDTH = 2;

// --- Metric Cycle ---
constexpr size_t K_JOSEPHUS_EDGE_METRIC_CYCLE = 4;
constexpr size_t K_JOSEPHUS_EDGE_METRIC_INDEX_SINGLE = 0;
constexpr size_t K_JOSEPHUS_EDGE_METRIC_INDEX_LARGE_STEP = 1;
constexpr size_t K_JOSEPHUS_EDGE_METRIC_INDEX_WRAPPING = 2;
constexpr size_t K_JOSEPHUS_EDGE_METRIC_INDEX_EQUAL_STEP = 3;

// --- Josephus Edge Domain ---
constexpr uint32_t K_JOSEPHUS_EDGE_SINGLE_MEMBER = 1;
constexpr uint32_t K_JOSEPHUS_EDGE_MIN_STEP = 2;
constexpr uint32_t K_JOSEPHUS_EDGE_LARGE_STEP_BASE = 50;
constexpr uint32_t K_JOSEPHUS_EDGE_LARGE_STEP_STEP = 25;
constexpr uint32_t K_JOSEPHUS_EDGE_PEOPLE_BASE = 6;
constexpr uint32_t K_JOSEPHUS_EDGE_PEOPLE_STEP = 3;
constexpr uint32_t K_JOSEPHUS_EDGE_MIN_GROUP = 1;
constexpr uint32_t K_JOSEPHUS_EDGE_STEP_OFFSET = 1;
constexpr uint32_t K_JOSEPHUS_EDGE_MEMBER_START = 0;
constexpr uint32_t K_JOSEPHUS_EDGE_REDUCTION_OFFSET = 1;

// --- Detail Count ---
constexpr size_t K_JOSEPHUS_EDGE_DETAIL_COUNT = 6;

// --- Josephus Edge Labels ---
const char* const K_JOSEPHUS_EDGE_LABEL_DOMAIN = "combinatorics";
const char* const K_JOSEPHUS_EDGE_LABEL_CATEGORY = "josephus_edge";
const char* const K_JOSEPHUS_EDGE_LABEL_UNIT = "positions";
const char* const K_JOSEPHUS_EDGE_NAME_SINGLE = "single_member";
const char* const K_JOSEPHUS_EDGE_NAME_LARGE_STEP = "large_step";
const char* const K_JOSEPHUS_EDGE_NAME_WRAPPING = "wrapping_step";
const char* const K_JOSEPHUS_EDGE_NAME_EQUAL_STEP = "equal_step";
const char* const K_JOSEPHUS_EDGE_DESC_SINGLE = "resolve a circle holding a single member";
const char* const K_JOSEPHUS_EDGE_DESC_LARGE_STEP = "resolve a circle whose step exceeds the group size";
const char* const K_JOSEPHUS_EDGE_DESC_WRAPPING = "resolve a step that wraps the circle multiple times";
const char* const K_JOSEPHUS_EDGE_DESC_EQUAL_STEP = "resolve a step equal to the group size";

// --- Module Configuration ---
constexpr uint32_t K_MODULE_VERSION = 1;
constexpr uint32_t K_NO_MODULE_FLAGS = 0;

// === Types ===

enum class JosephusEdgeMetric {
    SINGLE_MEMBER,
    LARGE_STEP,
    WRAPPING_STEP,
    EQUAL_STEP,
};

struct JosephusEdgeCaseSpec {
    std::string name;
    size_t caseNumber;
    uint32_t people;
    uint32_t step;
    uint32_t survivor;
    uint32_t lastEliminated;
    JosephusEdgeMetric metric;
};

struct JosephusEdgeDerived {
    std::string metricName;
    std::string description;
    uint32_t eliminationCount;
    uint32_t reducedSurvivor;
    bool isSingleMember;
    bool stepExceedsGroup;
};

// === Case Notes ===

const char* const K_JOSEPHUS_EDGE_CASE_NOTES[K_JOSEPHUS_EDGE_CASE_COUNT] = {
    "resolve a circle holding a single member only",
    "resolve a circle whose step is far larger than the group",
    "resolve a step that wraps the circle multiple times",
    "resolve a step equal to the group size",
    "simulate a single member circle elimination",
    "simulate a large step circle step by step",
    "simulate a wrapping step circle",
    "simulate a circle where the step equals the group",
    "resolve a single member circle with a huge step",
    "resolve a small group with a wrapping step",
    "simulate a two member circle with a large step",
    "resolve a group where the step double wraps",
    "resolve a circle sharing low member bits",
    "resolve a circle sharing high member bits",
    "simulate a mixed pattern group with a large step",
    "resolve a dense elimination order with wrapping",
    "simulate a sparse elimination order with a large step",
    "resolve a long running group with a wrapping step",
    "resolve a near final group with an equal step",
    "resolve the final edge case circle",
};

// === Case Tags ===

const char* const K_JOSEPHUS_EDGE_CASE_TAGS[K_JOSEPHUS_EDGE_CASE_COUNT] = {
    "single",
    "large_step",
    "wrapping",
    "equal_step",
    "sim_single",
    "sim_large",
    "sim_wrapping",
    "sim_equal",
    "single_huge",
    "small_wrapping",
    "two_large",
    "double_wrap",
    "shared_low",
    "shared_high",
    "mixed_large",
    "dense_wrap",
    "sparse_large",
    "long_wrap",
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

JosephusEdgeMetric ResolveJosephusEdgeMetric(size_t caseNumber)
{
    const size_t cycle = caseNumber % K_JOSEPHUS_EDGE_METRIC_CYCLE;
    if (cycle == K_JOSEPHUS_EDGE_METRIC_INDEX_SINGLE) {
        return JosephusEdgeMetric::SINGLE_MEMBER;
    }
    if (cycle == K_JOSEPHUS_EDGE_METRIC_INDEX_LARGE_STEP) {
        return JosephusEdgeMetric::LARGE_STEP;
    }
    if (cycle == K_JOSEPHUS_EDGE_METRIC_INDEX_WRAPPING) {
        return JosephusEdgeMetric::WRAPPING_STEP;
    }
    if (cycle == K_JOSEPHUS_EDGE_METRIC_INDEX_EQUAL_STEP) {
        return JosephusEdgeMetric::EQUAL_STEP;
    }
    return JosephusEdgeMetric::EQUAL_STEP;
}

const char* GetJosephusEdgeMetricName(JosephusEdgeMetric metric)
{
    if (metric == JosephusEdgeMetric::SINGLE_MEMBER) {
        return K_JOSEPHUS_EDGE_NAME_SINGLE;
    }
    if (metric == JosephusEdgeMetric::LARGE_STEP) {
        return K_JOSEPHUS_EDGE_NAME_LARGE_STEP;
    }
    if (metric == JosephusEdgeMetric::WRAPPING_STEP) {
        return K_JOSEPHUS_EDGE_NAME_WRAPPING;
    }
    return K_JOSEPHUS_EDGE_NAME_EQUAL_STEP;
}

const char* GetJosephusEdgeMetricDesc(JosephusEdgeMetric metric)
{
    if (metric == JosephusEdgeMetric::SINGLE_MEMBER) {
        return K_JOSEPHUS_EDGE_DESC_SINGLE;
    }
    if (metric == JosephusEdgeMetric::LARGE_STEP) {
        return K_JOSEPHUS_EDGE_DESC_LARGE_STEP;
    }
    if (metric == JosephusEdgeMetric::WRAPPING_STEP) {
        return K_JOSEPHUS_EDGE_DESC_WRAPPING;
    }
    return K_JOSEPHUS_EDGE_DESC_EQUAL_STEP;
}

uint32_t ResolveJosephusEdgePeople(size_t caseNumber)
{
    const size_t cycle = caseNumber % K_JOSEPHUS_EDGE_METRIC_CYCLE;
    if (cycle == K_JOSEPHUS_EDGE_METRIC_INDEX_SINGLE) {
        return K_JOSEPHUS_EDGE_SINGLE_MEMBER;
    }
    return K_JOSEPHUS_EDGE_PEOPLE_BASE + static_cast<uint32_t>(caseNumber) * K_JOSEPHUS_EDGE_PEOPLE_STEP;
}

uint32_t ResolveJosephusEdgeStep(size_t caseNumber, uint32_t people)
{
    const size_t cycle = caseNumber % K_JOSEPHUS_EDGE_METRIC_CYCLE;
    if (cycle == K_JOSEPHUS_EDGE_METRIC_INDEX_SINGLE) {
        return K_JOSEPHUS_EDGE_LARGE_STEP_BASE;
    }
    if (cycle == K_JOSEPHUS_EDGE_METRIC_INDEX_LARGE_STEP) {
        return K_JOSEPHUS_EDGE_LARGE_STEP_BASE + static_cast<uint32_t>(caseNumber) * K_JOSEPHUS_EDGE_LARGE_STEP_STEP;
    }
    if (cycle == K_JOSEPHUS_EDGE_METRIC_INDEX_WRAPPING) {
        return K_JOSEPHUS_EDGE_LARGE_STEP_BASE + static_cast<uint32_t>(caseNumber) * K_JOSEPHUS_EDGE_PEOPLE_STEP;
    }
    return people;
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

uint32_t JosephusEdgeSurvivor(uint32_t people, uint32_t step)
{
    uint32_t survivor = K_JOSEPHUS_EDGE_MEMBER_START;
    for (uint32_t index = K_JOSEPHUS_EDGE_MIN_GROUP; index <= people; index++) {
        survivor = (survivor + step) % index;
    }
    return survivor;
}

uint32_t SimulateJosephusEdge(uint32_t people, uint32_t step, uint32_t* lastEliminated)
{
    std::vector<uint32_t> circle;
    circle.reserve(people);
    for (uint32_t member = K_JOSEPHUS_EDGE_MEMBER_START; member < people; member++) {
        circle.push_back(member);
    }
    size_t position = K_JOSEPHUS_EDGE_MEMBER_START;
    while (circle.size() > K_JOSEPHUS_EDGE_MIN_GROUP) {
        position = (position + static_cast<size_t>(step) - K_JOSEPHUS_EDGE_STEP_OFFSET) % circle.size();
        *lastEliminated = circle[position];
        circle.erase(circle.begin() + static_cast<std::ptrdiff_t>(position));
    }
    return circle.front();
}

// === Helpers: Outcome Validation ===

bool ValidateJosephusEdgeOutcome(const JosephusEdgeCaseSpec& spec, uint32_t formulaSurvivor,
    uint32_t simulatedSurvivor)
{
    if (formulaSurvivor != simulatedSurvivor) {
        return false;
    }
    return formulaSurvivor == spec.survivor;
}

// === Case Spec ===

JosephusEdgeCaseSpec GetJosephusEdgeCaseSpec(size_t caseIndex)
{
    const size_t caseNumber = caseIndex + K_FIRST_CASE_NUMBER;
    const uint32_t people = ResolveJosephusEdgePeople(caseNumber);
    const uint32_t step = ResolveJosephusEdgeStep(caseNumber, people);
    uint32_t lastEliminated = people;
    const uint32_t survivor = SimulateJosephusEdge(people, step, &lastEliminated);
    return {
        BuildIndexedName("josephusEdgeCase", caseNumber),
        caseNumber,
        people,
        step,
        survivor,
        lastEliminated,
        ResolveJosephusEdgeMetric(caseNumber),
    };
}

JosephusEdgeDerived DeriveJosephusEdgeSummary(const JosephusEdgeCaseSpec& spec)
{
    JosephusEdgeDerived derived;
    derived.metricName = GetJosephusEdgeMetricName(spec.metric);
    derived.description = GetJosephusEdgeMetricDesc(spec.metric);
    derived.eliminationCount = spec.people - K_JOSEPHUS_EDGE_MIN_GROUP;
    derived.reducedSurvivor = JosephusEdgeSurvivor(spec.people - K_JOSEPHUS_EDGE_REDUCTION_OFFSET, spec.step);
    derived.isSingleMember = spec.people == K_JOSEPHUS_EDGE_SINGLE_MEMBER;
    derived.stepExceedsGroup = spec.step > spec.people;
    return derived;
}

// === Result Building ===

napi_value BuildJosephusEdgeOutputs(napi_env env, uint32_t people, uint32_t step)
{
    napi_value outputs = nullptr;
    NAPI_CALL(env, napi_create_array_with_length(env, K_JOSEPHUS_EDGE_DETAIL_COUNT, &outputs));
    for (size_t index = 0; index < K_JOSEPHUS_EDGE_DETAIL_COUNT; index++) {
        const uint32_t groupSize = people + static_cast<uint32_t>(index);
        const uint32_t survivor = JosephusEdgeSurvivor(groupSize, step);
        napi_value element = nullptr;
        NAPI_CALL(env, napi_create_uint32(env, survivor, &element));
        NAPI_CALL(env, napi_set_element(env, outputs, static_cast<uint32_t>(index), element));
    }
    return outputs;
}

napi_value BuildJosephusEdgeSeries(napi_env env, uint32_t people, uint32_t step)
{
    napi_value series = nullptr;
    NAPI_CALL(env, napi_create_array_with_length(env, K_JOSEPHUS_EDGE_DETAIL_COUNT, &series));
    for (size_t index = 0; index < K_JOSEPHUS_EDGE_DETAIL_COUNT; index++) {
        const uint32_t groupSize = people + static_cast<uint32_t>(index);
        uint32_t lastEliminated = groupSize;
        const uint32_t survivor = SimulateJosephusEdge(groupSize, step, &lastEliminated);
        napi_value element = nullptr;
        NAPI_CALL(env, napi_create_uint32(env, survivor, &element));
        NAPI_CALL(env, napi_set_element(env, series, static_cast<uint32_t>(index), element));
    }
    return series;
}

napi_value BuildJosephusEdgeResult(napi_env env, const JosephusEdgeCaseSpec& spec,
    const JosephusEdgeDerived& derived, size_t caseIndex, uint32_t formulaSurvivor, uint32_t simulatedSurvivor,
    napi_value outputs, napi_value series)
{
    napi_value result = nullptr;
    NAPI_CALL(env, napi_create_object(env, &result));
    SetNamedString(env, result, "name", spec.name);
    SetNamedString(env, result, "domain", K_JOSEPHUS_EDGE_LABEL_DOMAIN);
    SetNamedString(env, result, "category", K_JOSEPHUS_EDGE_LABEL_CATEGORY);
    SetNamedString(env, result, "unit", K_JOSEPHUS_EDGE_LABEL_UNIT);
    SetNamedString(env, result, "metric", derived.metricName);
    SetNamedString(env, result, "description", derived.description);
    SetNamedString(env, result, "note", K_JOSEPHUS_EDGE_CASE_NOTES[caseIndex]);
    SetNamedString(env, result, "tag", K_JOSEPHUS_EDGE_CASE_TAGS[caseIndex]);
    SetNamedUint32(env, result, "people", spec.people);
    SetNamedUint32(env, result, "step", spec.step);
    SetNamedUint32(env, result, "survivor", formulaSurvivor);
    SetNamedUint32(env, result, "simulatedSurvivor", simulatedSurvivor);
    SetNamedUint32(env, result, "lastEliminated", spec.lastEliminated);
    SetNamedUint32(env, result, "eliminationCount", derived.eliminationCount);
    SetNamedUint32(env, result, "reducedSurvivor", derived.reducedSurvivor);
    SetNamedBoolean(env, result, "isSingleMember", derived.isSingleMember);
    SetNamedBoolean(env, result, "stepExceedsGroup", derived.stepExceedsGroup);
    const bool passed = ValidateJosephusEdgeOutcome(spec, formulaSurvivor, simulatedSurvivor);
    SetNamedBoolean(env, result, "passed", passed);
    NAPI_CALL(env, napi_set_named_property(env, result, "outputs", outputs));
    NAPI_CALL(env, napi_set_named_property(env, result, "series", series));
    return result;
}

// === Test Entry ===

static napi_value RunJosephusEdgeCase(napi_env env, napi_callback_info info)
{
    void* callbackData = nullptr;
    size_t argc = K_ARGS_TWO;
    napi_value args[K_ARGS_TWO] = {nullptr};
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, args, nullptr, &callbackData));

    const size_t caseIndex = GetCaseIndex(callbackData);
    if (caseIndex >= K_JOSEPHUS_EDGE_CASE_COUNT) {
        napi_throw_error(env, nullptr, "invalid josephus edge case");
        return nullptr;
    }
    if (argc < K_ARGS_TWO) {
        napi_throw_type_error(env, nullptr, "people and step arguments are required");
        return nullptr;
    }
    uint32_t people = 0;
    uint32_t step = 0;
    if (!ReadUint32(env, args[K_ARG_INDEX_FIRST], "people must be a number", &people)) {
        return nullptr;
    }
    if (!ReadUint32(env, args[K_ARG_INDEX_SECOND], "step must be a number", &step)) {
        return nullptr;
    }
    if (people < K_JOSEPHUS_EDGE_MIN_GROUP || step < K_JOSEPHUS_EDGE_MIN_STEP) {
        napi_throw_range_error(env, nullptr, "people and step are out of range");
        return nullptr;
    }

    const JosephusEdgeCaseSpec spec = GetJosephusEdgeCaseSpec(caseIndex);
    const JosephusEdgeDerived derived = DeriveJosephusEdgeSummary(spec);
    const uint32_t formulaSurvivor = JosephusEdgeSurvivor(people, step);
    uint32_t lastEliminated = people;
    const uint32_t simulatedSurvivor = SimulateJosephusEdge(people, step, &lastEliminated);
    napi_value outputs = BuildJosephusEdgeOutputs(env, people, step);
    napi_value series = BuildJosephusEdgeSeries(env, people, step);
    return BuildJosephusEdgeResult(env, spec, derived, caseIndex, formulaSurvivor, simulatedSurvivor, outputs,
        series);
}

}  // namespace

static napi_value InitJosephusEdgeSuite(napi_env env, napi_value exports)
{
    std::vector<std::string> exportNames;
    std::vector<napi_property_descriptor> descriptors(K_JOSEPHUS_EDGE_CASE_COUNT);
    exportNames.reserve(K_JOSEPHUS_EDGE_CASE_COUNT);
    for (size_t caseIndex = 0; caseIndex < K_JOSEPHUS_EDGE_CASE_COUNT; caseIndex++) {
        exportNames.emplace_back(BuildIndexedName("testJosephusEdgeCase", caseIndex + K_FIRST_CASE_NUMBER));
        descriptors[caseIndex] = napi_property_descriptor{exportNames.back().c_str(), nullptr, RunJosephusEdgeCase,
            nullptr, nullptr, nullptr, napi_default,
            reinterpret_cast<void*>(static_cast<uintptr_t>(caseIndex))};
    }
    NAPI_CALL(env, napi_define_properties(env, exports, descriptors.size(), descriptors.data()));
    return exports;
}

static napi_module g_josephusEdgeSuiteModule = {
    .nm_version = K_MODULE_VERSION,
    .nm_flags = K_NO_MODULE_FLAGS,
    .nm_filename = nullptr,
    .nm_register_func = InitJosephusEdgeSuite,
    .nm_modname = "josephus_edge_suite",
    .nm_priv = nullptr,
};

extern "C" __attribute__((constructor)) void RegisterJosephusEdgeSuiteModule(void)
{
    napi_module_register(&g_josephusEdgeSuiteModule);
}
