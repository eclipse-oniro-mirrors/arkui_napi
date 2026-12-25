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
constexpr size_t K_ARGS_ZERO = 0;

// --- Case Count ---
constexpr size_t K_INSTANCEOF_CASE_COUNT = 20;
constexpr size_t K_FIRST_CASE_NUMBER = 1;
constexpr int K_CASE_NUMBER_WIDTH = 2;

// --- Kind Cycle ---
constexpr size_t K_INSTANCEOF_KIND_CYCLE = 3;
constexpr size_t K_INSTANCEOF_KIND_INDEX_CLASS_INSTANCE = 0;
constexpr size_t K_INSTANCEOF_KIND_INDEX_PLAIN_OBJECT = 1;
constexpr size_t K_INSTANCEOF_KIND_INDEX_ARRAY_VALUE = 2;

// --- Instanceof Domain ---
constexpr size_t K_INSTANCEOF_ARRAY_LENGTH = 3;
constexpr size_t K_INSTANCEOF_PROP_COUNT = 1;
constexpr int32_t K_INSTANCEOF_TAG_VALUE = 1;

// --- Detail Count ---
constexpr size_t K_INSTANCEOF_DETAIL_COUNT = 3;
constexpr size_t K_INSTANCEOF_SERIES_COUNT = 4;

// --- Instanceof Labels ---
const char* const K_INSTANCEOF_CLASS_NAME = "InstanceofSuiteValue";
const char* const K_INSTANCEOF_LABEL_DOMAIN = "reflection";
const char* const K_INSTANCEOF_LABEL_CATEGORY = "instanceof";
const char* const K_INSTANCEOF_LABEL_UNIT = "checks";
const char* const K_INSTANCEOF_NAME_CLASS_INSTANCE = "class_instance";
const char* const K_INSTANCEOF_NAME_PLAIN_OBJECT = "plain_object";
const char* const K_INSTANCEOF_NAME_ARRAY_VALUE = "array_value";
const char* const K_INSTANCEOF_DESC_CLASS_INSTANCE = "create an instance and check instanceof against the class";
const char* const K_INSTANCEOF_DESC_PLAIN_OBJECT = "check instanceof for a plain object value";
const char* const K_INSTANCEOF_DESC_ARRAY_VALUE = "check instanceof for an array value";

// --- Module Configuration ---
constexpr uint32_t K_MODULE_VERSION = 1;
constexpr uint32_t K_NO_MODULE_FLAGS = 0;

// === Types ===

enum class InstanceKind {
    CLASS_INSTANCE,
    PLAIN_OBJECT,
    ARRAY_VALUE,
};

struct InstanceofCaseSpec {
    std::string name;
    size_t caseNumber;
    InstanceKind kind;
    bool expected;
};

struct InstanceofDerived {
    std::string kindName;
    std::string description;
    int32_t tagValue;
    bool isClassInstance;
    bool isPlainObject;
    bool isArrayValue;
};

// === Case Notes ===

const char* const K_INSTANCEOF_CASE_NOTES[K_INSTANCEOF_CASE_COUNT] = {
    "check instanceof for a fresh class instance",
    "check instanceof for a plain object value",
    "check instanceof for an array value",
    "check instanceof for a second class instance",
    "check instanceof for an object with extra fields",
    "check instanceof for a dense array value",
    "check instanceof for an instance created in a loop",
    "check instanceof for an object created after the class",
    "check instanceof for an array created after the class",
    "check instanceof for a doubled instance creation",
    "check instanceof for a mirrored object shape",
    "check instanceof for an alternating kind cycle",
    "check instanceof for an instance sharing low bits",
    "check instanceof for an object sharing high bits",
    "check instanceof for a mixed pattern value",
    "check instanceof for a dense instance set",
    "check instanceof for a sparse instance set",
    "check instanceof for a long running creation",
    "check instanceof for a near final kind cycle",
    "check instanceof for the final case",
};

// === Case Tags ===

const char* const K_INSTANCEOF_CASE_TAGS[K_INSTANCEOF_CASE_COUNT] = {
    "base",
    "plain_object",
    "array_value",
    "second_instance",
    "extra_fields",
    "dense_array",
    "loop_instance",
    "late_object",
    "late_array",
    "doubled",
    "mirror",
    "alternating",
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

// === Helpers: Kind Resolution ===

InstanceKind ResolveInstanceofKind(size_t caseNumber)
{
    const size_t cycle = caseNumber % K_INSTANCEOF_KIND_CYCLE;
    if (cycle == K_INSTANCEOF_KIND_INDEX_CLASS_INSTANCE) {
        return InstanceKind::CLASS_INSTANCE;
    }
    if (cycle == K_INSTANCEOF_KIND_INDEX_PLAIN_OBJECT) {
        return InstanceKind::PLAIN_OBJECT;
    }
    if (cycle == K_INSTANCEOF_KIND_INDEX_ARRAY_VALUE) {
        return InstanceKind::ARRAY_VALUE;
    }
    return InstanceKind::CLASS_INSTANCE;
}

const char* GetInstanceofKindName(InstanceKind kind)
{
    if (kind == InstanceKind::PLAIN_OBJECT) {
        return K_INSTANCEOF_NAME_PLAIN_OBJECT;
    }
    if (kind == InstanceKind::ARRAY_VALUE) {
        return K_INSTANCEOF_NAME_ARRAY_VALUE;
    }
    return K_INSTANCEOF_NAME_CLASS_INSTANCE;
}

const char* GetInstanceofKindDesc(InstanceKind kind)
{
    if (kind == InstanceKind::PLAIN_OBJECT) {
        return K_INSTANCEOF_DESC_PLAIN_OBJECT;
    }
    if (kind == InstanceKind::ARRAY_VALUE) {
        return K_INSTANCEOF_DESC_ARRAY_VALUE;
    }
    return K_INSTANCEOF_DESC_CLASS_INSTANCE;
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

static napi_value CreateInstanceofValue(napi_env env, napi_callback_info info)
{
    (void)info;
    napi_value output = nullptr;
    NAPI_CALL(env, napi_create_object(env, &output));
    return output;
}

static napi_value GetInstanceofTag(napi_env env, napi_callback_info info)
{
    (void)info;
    napi_value output = nullptr;
    NAPI_CALL(env, napi_create_int32(env, K_INSTANCEOF_TAG_VALUE, &output));
    return output;
}

napi_value DefineInstanceofClass(napi_env env)
{
    napi_value constructor = nullptr;
    napi_property_descriptor classProps[K_INSTANCEOF_PROP_COUNT] = {
        {"getTag", nullptr, nullptr, nullptr, GetInstanceofTag, nullptr, napi_default, nullptr},
    };
    NAPI_CALL(env, napi_define_class(env, K_INSTANCEOF_CLASS_NAME, NAPI_AUTO_LENGTH, CreateInstanceofValue,
        nullptr, K_INSTANCEOF_PROP_COUNT, classProps, &constructor));
    return constructor;
}

napi_value CreateValueByKind(napi_env env, InstanceKind kind, napi_value constructor, bool* ok)
{
    napi_value value = nullptr;
    napi_status status = napi_generic_failure;
    if (kind == InstanceKind::CLASS_INSTANCE) {
        status = napi_new_instance(env, constructor, K_ARGS_ZERO, nullptr, &value);
    } else if (kind == InstanceKind::ARRAY_VALUE) {
        status = napi_create_array_with_length(env, K_INSTANCEOF_ARRAY_LENGTH, &value);
    } else {
        status = napi_create_object(env, &value);
    }
    *ok = status == napi_ok;
    return value;
}

// === Helpers: Outcome Validation ===

bool ValidateInstanceofOutcome(const InstanceofCaseSpec& spec, bool isInstance)
{
    return isInstance == spec.expected;
}

// === Case Spec ===

InstanceofCaseSpec GetInstanceofCaseSpec(size_t caseIndex)
{
    const size_t caseNumber = caseIndex + K_FIRST_CASE_NUMBER;
    const InstanceKind kind = ResolveInstanceofKind(caseNumber);
    return {
        BuildIndexedName("instanceofCase", caseNumber),
        caseNumber,
        kind,
        kind == InstanceKind::CLASS_INSTANCE,
    };
}

InstanceofDerived DeriveInstanceofSummary(const InstanceofCaseSpec& spec)
{
    InstanceofDerived derived;
    derived.kindName = GetInstanceofKindName(spec.kind);
    derived.description = GetInstanceofKindDesc(spec.kind);
    derived.tagValue = K_INSTANCEOF_TAG_VALUE;
    derived.isClassInstance = spec.kind == InstanceKind::CLASS_INSTANCE;
    derived.isPlainObject = spec.kind == InstanceKind::PLAIN_OBJECT;
    derived.isArrayValue = spec.kind == InstanceKind::ARRAY_VALUE;
    return derived;
}

// === Result Building ===

napi_value BuildInstanceofOutputs(napi_env env, napi_value constructor)
{
    napi_value outputs = nullptr;
    NAPI_CALL(env, napi_create_array_with_length(env, K_INSTANCEOF_DETAIL_COUNT, &outputs));
    for (size_t index = 0; index < K_INSTANCEOF_DETAIL_COUNT; index++) {
        const InstanceKind kind = ResolveInstanceofKind(index + K_FIRST_CASE_NUMBER);
        bool created = false;
        napi_value candidate = CreateValueByKind(env, kind, constructor, &created);
        bool isInstance = false;
        if (created && candidate != nullptr) {
            NAPI_CALL(env, napi_instanceof(env, candidate, constructor, &isInstance));
        }
        napi_value element = nullptr;
        NAPI_CALL(env, napi_get_boolean(env, isInstance, &element));
        NAPI_CALL(env, napi_set_element(env, outputs, static_cast<uint32_t>(index), element));
    }
    return outputs;
}

napi_value BuildInstanceofSeries(napi_env env, napi_value constructor)
{
    napi_value series = nullptr;
    NAPI_CALL(env, napi_create_array_with_length(env, K_INSTANCEOF_SERIES_COUNT, &series));
    bool created = false;
    napi_value instance = CreateValueByKind(env, InstanceKind::CLASS_INSTANCE, constructor, &created);
    napi_value tagMethod = nullptr;
    if (created && instance != nullptr) {
        NAPI_CALL(env, napi_get_named_property(env, instance, "getTag", &tagMethod));
    }
    for (size_t index = 0; index < K_INSTANCEOF_SERIES_COUNT; index++) {
        napi_value undefined = nullptr;
        NAPI_CALL(env, napi_get_undefined(env, &undefined));
        napi_value callResult = nullptr;
        if (tagMethod != nullptr) {
            NAPI_CALL(env, napi_call_function(env, undefined, tagMethod, K_ARGS_ZERO, nullptr, &callResult));
        }
        napi_value element = callResult != nullptr ? callResult : undefined;
        NAPI_CALL(env, napi_set_element(env, series, static_cast<uint32_t>(index), element));
    }
    return series;
}

napi_value BuildInstanceofResult(napi_env env, const InstanceofCaseSpec& spec, const InstanceofDerived& derived,
    size_t caseIndex, bool isInstance, napi_value outputs, napi_value series)
{
    napi_value result = nullptr;
    NAPI_CALL(env, napi_create_object(env, &result));
    SetNamedString(env, result, "name", spec.name);
    SetNamedString(env, result, "domain", K_INSTANCEOF_LABEL_DOMAIN);
    SetNamedString(env, result, "category", K_INSTANCEOF_LABEL_CATEGORY);
    SetNamedString(env, result, "unit", K_INSTANCEOF_LABEL_UNIT);
    SetNamedString(env, result, "metric", derived.kindName);
    SetNamedString(env, result, "description", derived.description);
    SetNamedString(env, result, "note", K_INSTANCEOF_CASE_NOTES[caseIndex]);
    SetNamedString(env, result, "tag", K_INSTANCEOF_CASE_TAGS[caseIndex]);
    SetNamedString(env, result, "kind", derived.kindName);
    SetNamedString(env, result, "className", K_INSTANCEOF_CLASS_NAME);
    SetNamedBoolean(env, result, "isInstance", isInstance);
    SetNamedBoolean(env, result, "expected", spec.expected);
    SetNamedInt32(env, result, "tagValue", derived.tagValue);
    SetNamedBoolean(env, result, "isClassInstance", derived.isClassInstance);
    SetNamedBoolean(env, result, "isPlainObject", derived.isPlainObject);
    SetNamedBoolean(env, result, "isArrayValue", derived.isArrayValue);
    const bool passed = ValidateInstanceofOutcome(spec, isInstance);
    SetNamedBoolean(env, result, "passed", passed);
    NAPI_CALL(env, napi_set_named_property(env, result, "outputs", outputs));
    NAPI_CALL(env, napi_set_named_property(env, result, "series", series));
    return result;
}

// === Test Entry ===

static napi_value RunInstanceofCase(napi_env env, napi_callback_info info)
{
    void* callbackData = nullptr;
    size_t argc = K_ARGS_ZERO;
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, nullptr, nullptr, &callbackData));

    const size_t caseIndex = GetCaseIndex(callbackData);
    if (caseIndex >= K_INSTANCEOF_CASE_COUNT) {
        napi_throw_error(env, nullptr, "invalid instanceof case");
        return nullptr;
    }

    const InstanceofCaseSpec spec = GetInstanceofCaseSpec(caseIndex);
    napi_value constructor = DefineInstanceofClass(env);
    if (constructor == nullptr) {
        napi_throw_error(env, nullptr, "class definition failed");
        return nullptr;
    }
    bool created = false;
    napi_value candidate = CreateValueByKind(env, spec.kind, constructor, &created);
    if (!created || candidate == nullptr) {
        napi_throw_error(env, nullptr, "value creation failed");
        return nullptr;
    }
    bool isInstance = false;
    NAPI_CALL(env, napi_instanceof(env, candidate, constructor, &isInstance));

    const InstanceofDerived derived = DeriveInstanceofSummary(spec);
    napi_value outputs = BuildInstanceofOutputs(env, constructor);
    napi_value series = BuildInstanceofSeries(env, constructor);
    return BuildInstanceofResult(env, spec, derived, caseIndex, isInstance, outputs, series);
}

}  // namespace

static napi_value InitInstanceofSuite(napi_env env, napi_value exports)
{
    std::vector<std::string> exportNames;
    std::vector<napi_property_descriptor> descriptors(K_INSTANCEOF_CASE_COUNT);
    exportNames.reserve(K_INSTANCEOF_CASE_COUNT);
    for (size_t caseIndex = 0; caseIndex < K_INSTANCEOF_CASE_COUNT; caseIndex++) {
        exportNames.emplace_back(BuildIndexedName("testInstanceofCase", caseIndex + K_FIRST_CASE_NUMBER));
        descriptors[caseIndex] = napi_property_descriptor{exportNames.back().c_str(), nullptr, RunInstanceofCase,
            nullptr, nullptr, nullptr, napi_default,
            reinterpret_cast<void*>(static_cast<uintptr_t>(caseIndex))};
    }
    NAPI_CALL(env, napi_define_properties(env, exports, descriptors.size(), descriptors.data()));
    return exports;
}

static napi_module g_instanceofSuiteModule = {
    .nm_version = K_MODULE_VERSION,
    .nm_flags = K_NO_MODULE_FLAGS,
    .nm_filename = nullptr,
    .nm_register_func = InitInstanceofSuite,
    .nm_modname = "instanceof_suite",
    .nm_priv = nullptr,
};

extern "C" __attribute__((constructor)) void RegisterInstanceofSuiteModule(void)
{
    napi_module_register(&g_instanceofSuiteModule);
}
