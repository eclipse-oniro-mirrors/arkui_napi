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
constexpr size_t K_JOSEPHUS_CASE_COUNT = 20;
constexpr size_t K_FIRST_CASE_NUMBER = 1;
constexpr int K_CASE_NUMBER_WIDTH = 2;

// --- Metric Cycle ---
constexpr size_t K_JOSEPHUS_METRIC_CYCLE = 3;
constexpr size_t K_JOSEPHUS_METRIC_INDEX_SURVIVOR = 0;
constexpr size_t K_JOSEPHUS_METRIC_INDEX_SIMULATION = 1;
constexpr size_t K_JOSEPHUS_METRIC_INDEX_FORMULA = 2;

// --- Josephus Domain ---
constexpr uint32_t K_JOSEPHUS_PEOPLE_BASE = 5;
constexpr uint32_t K_JOSEPHUS_PEOPLE_STEP = 2;
constexpr uint32_t K_JOSEPHUS_STEP_BASE = 2;
constexpr uint32_t K_JOSEPHUS_STEP_CYCLE = 3;
constexpr uint32_t K_JOSEPHUS_MIN_GROUP = 1;
constexpr uint32_t K_JOSEPHUS_MIN_STEP = 2;
constexpr uint32_t K_JOSEPHUS_STEP_OFFSET = 1;
constexpr uint32_t K_JOSEPHUS_LARGE_GROUP_THRESHOLD = 10;
constexpr uint32_t K_JOSEPHUS_REDUCED_OFFSET = 1;
constexpr uint32_t K_JOSEPHUS_REDUCTION_OFFSET = 1;
constexpr uint32_t K_JOSEPHUS_MEMBER_START = 0;

// --- Detail Count ---
constexpr size_t K_JOSEPHUS_DETAIL_COUNT = 6;

// --- Josephus Labels ---
const char* const K_JOSEPHUS_LABEL_DOMAIN = "combinatorics";
const char* const K_JOSEPHUS_LABEL_CATEGORY = "josephus";
const char* const K_JOSEPHUS_LABEL_UNIT = "positions";
const char* const K_JOSEPHUS_NAME_SURVIVOR = "survivor";
const char* const K_JOSEPHUS_NAME_SIMULATION = "simulation";
const char* const K_JOSEPHUS_NAME_FORMULA = "formula";
const char* const K_JOSEPHUS_DESC_SURVIVOR = "resolve the last remaining position in the circle";
const char* const K_JOSEPHUS_DESC_SIMULATION = "walk the elimination order step by step";
const char* const K_JOSEPHUS_DESC_FORMULA = "apply the recursive survivor recurrence";

// --- Module Configuration ---
constexpr uint32_t K_MODULE_VERSION = 1;
constexpr uint32_t K_NO_MODULE_FLAGS = 0;

// === Types ===

enum class JosephusMetric {
    SURVIVOR,
    SIMULATION,
    FORMULA,
};

struct JosephusCaseSpec {
    std::string name;
    size_t caseNumber;
    uint32_t people;
    uint32_t step;
    uint32_t survivor;
    uint32_t lastEliminated;
    JosephusMetric metric;
};

struct JosephusDerived {
    std::string metricName;
    std::string description;
    uint32_t eliminationCount;
    uint32_t reducedSurvivor;
    bool isLargeGroup;
    bool formulasAgree;
};

// === Case Notes ===

const char* const K_JOSEPHUS_CASE_NOTES[K_JOSEPHUS_CASE_COUNT] = {
    "resolve the survivor of the base circle",
    "simulate the elimination order step by step",
    "apply the recurrence formula to the base circle",
    "resolve a survivor for a small even circle",
    "simulate a circle with a small step value",
    "apply the recurrence to a doubled group",
    "resolve a survivor for an odd sized circle",
    "simulate a circle with a large step value",
    "apply the recurrence to a mirrored group",
    "resolve a survivor for a single person circle",
    "simulate a circle where the step wraps fully",
    "apply the recurrence to a wide group",
    "resolve a survivor for a group sharing low bits",
    "simulate a group sharing high bits",
    "apply the recurrence to a mixed pattern group",
    "resolve a survivor for a dense elimination order",
    "simulate a sparse elimination order",
    "apply the recurrence to a long running group",
    "resolve a survivor for a near final group",
    "resolve the survivor for the final case",
};

// === Case Tags ===

const char* const K_JOSEPHUS_CASE_TAGS[K_JOSEPHUS_CASE_COUNT] = {
    "base",
    "simulation",
    "formula",
    "even_group",
    "small_step",
    "doubled",
    "odd_group",
    "large_step",
    "mirror",
    "single",
    "wrapping",
    "wide",
    "shared_low",
    "shared_high",
    "mixed",
    "dense",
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

JosephusMetric ResolveJosephusMetric(size_t caseNumber)
{
    const size_t cycle = caseNumber % K_JOSEPHUS_METRIC_CYCLE;
    if (cycle == K_JOSEPHUS_METRIC_INDEX_SURVIVOR) {
        return JosephusMetric::SURVIVOR;
    }
    if (cycle == K_JOSEPHUS_METRIC_INDEX_SIMULATION) {
        return JosephusMetric::SIMULATION;
    }
    if (cycle == K_JOSEPHUS_METRIC_INDEX_FORMULA) {
        return JosephusMetric::FORMULA;
    }
    return JosephusMetric::SURVIVOR;
}

const char* GetJosephusMetricName(JosephusMetric metric)
{
    if (metric == JosephusMetric::SIMULATION) {
        return K_JOSEPHUS_NAME_SIMULATION;
    }
    if (metric == JosephusMetric::FORMULA) {
        return K_JOSEPHUS_NAME_FORMULA;
    }
    return K_JOSEPHUS_NAME_SURVIVOR;
}

const char* GetJosephusMetricDesc(JosephusMetric metric)
{
    if (metric == JosephusMetric::SIMULATION) {
        return K_JOSEPHUS_DESC_SIMULATION;
    }
    if (metric == JosephusMetric::FORMULA) {
        return K_JOSEPHUS_DESC_FORMULA;
    }
    return K_JOSEPHUS_DESC_SURVIVOR;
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

uint32_t JosephusSurvivor(uint32_t people, uint32_t step)
{
    uint32_t survivor = K_JOSEPHUS_MEMBER_START;
    for (uint32_t index = K_JOSEPHUS_MIN_GROUP; index <= people; index++) {
        survivor = (survivor + step) % index;
    }
    return survivor;
}

uint32_t SimulateJosephus(uint32_t people, uint32_t step, uint32_t* lastEliminated)
{
    std::vector<uint32_t> circle;
    circle.reserve(people);
    for (uint32_t member = K_JOSEPHUS_MEMBER_START; member < people; member++) {
        circle.push_back(member);
    }
    size_t position = K_JOSEPHUS_MEMBER_START;
    while (circle.size() > K_JOSEPHUS_MIN_GROUP) {
        position = (position + static_cast<size_t>(step) - K_JOSEPHUS_STEP_OFFSET) % circle.size();
        *lastEliminated = circle[position];
        circle.erase(circle.begin() + static_cast<std::ptrdiff_t>(position));
    }
    return circle.front();
}

// === Helpers: Outcome Validation ===

bool ValidateJosephusOutcome(const JosephusCaseSpec& spec, uint32_t formulaSurvivor, uint32_t simulatedSurvivor)
{
    if (formulaSurvivor != simulatedSurvivor) {
        return false;
    }
    return formulaSurvivor == spec.survivor;
}

// === Case Spec ===

JosephusCaseSpec GetJosephusCaseSpec(size_t caseIndex)
{
    const size_t caseNumber = caseIndex + K_FIRST_CASE_NUMBER;
    const uint32_t people = K_JOSEPHUS_PEOPLE_BASE + static_cast<uint32_t>(caseNumber) * K_JOSEPHUS_PEOPLE_STEP;
    const uint32_t step = K_JOSEPHUS_STEP_BASE + static_cast<uint32_t>(caseNumber) % K_JOSEPHUS_STEP_CYCLE;
    uint32_t lastEliminated = people;
    const uint32_t survivor = SimulateJosephus(people, step, &lastEliminated);
    return {
        BuildIndexedName("josephusCase", caseNumber),
        caseNumber,
        people,
        step,
        survivor,
        lastEliminated,
        ResolveJosephusMetric(caseNumber),
    };
}

JosephusDerived DeriveJosephusSummary(const JosephusCaseSpec& spec)
{
    JosephusDerived derived;
    derived.metricName = GetJosephusMetricName(spec.metric);
    derived.description = GetJosephusMetricDesc(spec.metric);
    derived.eliminationCount = spec.people - K_JOSEPHUS_MIN_GROUP;
    derived.reducedSurvivor = JosephusSurvivor(spec.people - K_JOSEPHUS_REDUCED_OFFSET, spec.step);
    derived.isLargeGroup = spec.people > K_JOSEPHUS_LARGE_GROUP_THRESHOLD;
    derived.formulasAgree = JosephusSurvivor(spec.people, spec.step) == spec.survivor;
    return derived;
}

// === Result Building ===

napi_value BuildJosephusOutputs(napi_env env, uint32_t people, uint32_t step)
{
    napi_value outputs = nullptr;
    NAPI_CALL(env, napi_create_array_with_length(env, K_JOSEPHUS_DETAIL_COUNT, &outputs));
    for (size_t index = 0; index < K_JOSEPHUS_DETAIL_COUNT; index++) {
        const uint32_t groupSize = people - static_cast<uint32_t>(index);
        uint32_t lastEliminated = groupSize;
        const uint32_t survivor = SimulateJosephus(groupSize, step, &lastEliminated);
        napi_value element = nullptr;
        NAPI_CALL(env, napi_create_uint32(env, survivor, &element));
        NAPI_CALL(env, napi_set_element(env, outputs, static_cast<uint32_t>(index), element));
    }
    return outputs;
}

napi_value BuildJosephusSeries(napi_env env, uint32_t people, uint32_t step)
{
    napi_value series = nullptr;
    NAPI_CALL(env, napi_create_array_with_length(env, K_JOSEPHUS_DETAIL_COUNT, &series));
    for (size_t index = 0; index < K_JOSEPHUS_DETAIL_COUNT; index++) {
        const uint32_t groupSize = people - static_cast<uint32_t>(index) - K_JOSEPHUS_REDUCTION_OFFSET;
        const uint32_t survivor = JosephusSurvivor(groupSize, step);
        napi_value element = nullptr;
        NAPI_CALL(env, napi_create_uint32(env, survivor, &element));
        NAPI_CALL(env, napi_set_element(env, series, static_cast<uint32_t>(index), element));
    }
    return series;
}

napi_value BuildJosephusResult(napi_env env, const JosephusCaseSpec& spec, const JosephusDerived& derived,
    size_t caseIndex, uint32_t formulaSurvivor, uint32_t simulatedSurvivor, napi_value outputs, napi_value series)
{
    napi_value result = nullptr;
    NAPI_CALL(env, napi_create_object(env, &result));
    SetNamedString(env, result, "name", spec.name);
    SetNamedString(env, result, "domain", K_JOSEPHUS_LABEL_DOMAIN);
    SetNamedString(env, result, "category", K_JOSEPHUS_LABEL_CATEGORY);
    SetNamedString(env, result, "unit", K_JOSEPHUS_LABEL_UNIT);
    SetNamedString(env, result, "metric", derived.metricName);
    SetNamedString(env, result, "description", derived.description);
    SetNamedString(env, result, "note", K_JOSEPHUS_CASE_NOTES[caseIndex]);
    SetNamedString(env, result, "tag", K_JOSEPHUS_CASE_TAGS[caseIndex]);
    SetNamedUint32(env, result, "people", spec.people);
    SetNamedUint32(env, result, "step", spec.step);
    SetNamedUint32(env, result, "survivor", formulaSurvivor);
    SetNamedUint32(env, result, "simulatedSurvivor", simulatedSurvivor);
    SetNamedUint32(env, result, "lastEliminated", spec.lastEliminated);
    SetNamedUint32(env, result, "eliminationCount", derived.eliminationCount);
    SetNamedUint32(env, result, "reducedSurvivor", derived.reducedSurvivor);
    SetNamedBoolean(env, result, "isLargeGroup", derived.isLargeGroup);
    SetNamedBoolean(env, result, "formulasAgree", derived.formulasAgree);
    const bool passed = ValidateJosephusOutcome(spec, formulaSurvivor, simulatedSurvivor);
    SetNamedBoolean(env, result, "passed", passed);
    NAPI_CALL(env, napi_set_named_property(env, result, "outputs", outputs));
    NAPI_CALL(env, napi_set_named_property(env, result, "series", series));
    return result;
}

// === Test Entry ===

static napi_value RunJosephusCase(napi_env env, napi_callback_info info)
{
    void* callbackData = nullptr;
    size_t argc = K_ARGS_TWO;
    napi_value args[K_ARGS_TWO] = {nullptr};
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, args, nullptr, &callbackData));

    const size_t caseIndex = GetCaseIndex(callbackData);
    if (caseIndex >= K_JOSEPHUS_CASE_COUNT) {
        napi_throw_error(env, nullptr, "invalid josephus case");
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
    if (people < K_JOSEPHUS_MIN_GROUP || step < K_JOSEPHUS_MIN_STEP) {
        napi_throw_range_error(env, nullptr, "people and step are out of range");
        return nullptr;
    }

    const JosephusCaseSpec spec = GetJosephusCaseSpec(caseIndex);
    const JosephusDerived derived = DeriveJosephusSummary(spec);
    const uint32_t formulaSurvivor = JosephusSurvivor(people, step);
    uint32_t lastEliminated = people;
    const uint32_t simulatedSurvivor = SimulateJosephus(people, step, &lastEliminated);
    napi_value outputs = BuildJosephusOutputs(env, people, step);
    napi_value series = BuildJosephusSeries(env, people, step);
    return BuildJosephusResult(env, spec, derived, caseIndex, formulaSurvivor, simulatedSurvivor, outputs, series);
}

}  // namespace

static napi_value InitJosephusSuite(napi_env env, napi_value exports)
{
    std::vector<std::string> exportNames;
    std::vector<napi_property_descriptor> descriptors(K_JOSEPHUS_CASE_COUNT);
    exportNames.reserve(K_JOSEPHUS_CASE_COUNT);
    for (size_t caseIndex = 0; caseIndex < K_JOSEPHUS_CASE_COUNT; caseIndex++) {
        exportNames.emplace_back(BuildIndexedName("testJosephusCase", caseIndex + K_FIRST_CASE_NUMBER));
        descriptors[caseIndex] = napi_property_descriptor{exportNames.back().c_str(), nullptr, RunJosephusCase,
            nullptr, nullptr, nullptr, napi_default,
            reinterpret_cast<void*>(static_cast<uintptr_t>(caseIndex))};
    }
    NAPI_CALL(env, napi_define_properties(env, exports, descriptors.size(), descriptors.data()));
    return exports;
}

static napi_module g_josephusSuiteModule = {
    .nm_version = K_MODULE_VERSION,
    .nm_flags = K_NO_MODULE_FLAGS,
    .nm_filename = nullptr,
    .nm_register_func = InitJosephusSuite,
    .nm_modname = "josephus_suite",
    .nm_priv = nullptr,
};

extern "C" __attribute__((constructor)) void RegisterJosephusSuiteModule(void)
{
    napi_module_register(&g_josephusSuiteModule);
}
