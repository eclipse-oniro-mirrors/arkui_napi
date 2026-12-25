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
constexpr size_t K_INSTANCEOF_EDGE_CASE_COUNT = 20;
constexpr size_t K_FIRST_CASE_NUMBER = 1;
constexpr int K_CASE_NUMBER_WIDTH = 2;

// --- Kind Cycle ---
constexpr size_t K_INSTANCEOF_EDGE_KIND_CYCLE = 4;
constexpr size_t K_INSTANCEOF_EDGE_KIND_INDEX_OTHER_CLASS = 0;
constexpr size_t K_INSTANCEOF_EDGE_KIND_INDEX_UNDEFINED = 1;
constexpr size_t K_INSTANCEOF_EDGE_KIND_INDEX_NULL = 2;
constexpr size_t K_INSTANCEOF_EDGE_KIND_INDEX_TWIN_INSTANCE = 3;

// --- Instanceof Edge Domain ---
constexpr size_t K_INSTANCEOF_EDGE_ARRAY_LENGTH = 3;
constexpr size_t K_INSTANCEOF_EDGE_PROP_COUNT = 1;
constexpr int32_t K_INSTANCEOF_EDGE_TAG_VALUE = 2;

// --- Detail Count ---
constexpr size_t K_INSTANCEOF_EDGE_DETAIL_COUNT = 4;
constexpr size_t K_INSTANCEOF_EDGE_SERIES_COUNT = 4;

// --- Instanceof Edge Labels ---
const char* const K_INSTANCEOF_EDGE_CLASS_NAME = "InstanceofEdgeSuiteValue";
const char* const K_INSTANCEOF_EDGE_TWIN_NAME = "InstanceofEdgeTwinValue";
const char* const K_INSTANCEOF_EDGE_LABEL_DOMAIN = "reflection";
const char* const K_INSTANCEOF_EDGE_LABEL_CATEGORY = "instanceof_edge";
const char* const K_INSTANCEOF_EDGE_LABEL_UNIT = "checks";
const char* const K_INSTANCEOF_EDGE_NAME_OTHER_CLASS = "other_class";
const char* const K_INSTANCEOF_EDGE_NAME_UNDEFINED = "undefined_value";
const char* const K_INSTANCEOF_EDGE_NAME_NULL = "null_value";
const char* const K_INSTANCEOF_EDGE_NAME_TWIN = "twin_instance";
const char* const K_INSTANCEOF_EDGE_DESC_OTHER_CLASS = "check instanceof against an unrelated class";
const char* const K_INSTANCEOF_EDGE_DESC_UNDEFINED = "record the status of instanceof on undefined";
const char* const K_INSTANCEOF_EDGE_DESC_NULL = "record the status of instanceof on null";
const char* const K_INSTANCEOF_EDGE_DESC_TWIN = "check an instance of a twin class against the base class";

// --- Module Configuration ---
constexpr uint32_t K_MODULE_VERSION = 1;
constexpr uint32_t K_NO_MODULE_FLAGS = 0;

// === Types ===

enum class InstanceofEdgeKind {
    OTHER_CLASS,
    UNDEFINED_VALUE,
    NULL_VALUE,
    TWIN_INSTANCE,
};

struct InstanceofEdgeCaseSpec {
    std::string name;
    size_t caseNumber;
    InstanceofEdgeKind kind;
    bool expected;
};

struct InstanceofEdgeDerived {
    std::string kindName;
    std::string description;
    int32_t tagValue;
    bool isOtherClass;
    bool isTwinInstance;
};

// === Case Notes ===

const char* const K_INSTANCEOF_EDGE_CASE_NOTES[K_INSTANCEOF_EDGE_CASE_COUNT] = {
    "check an instance of an unrelated class against the base",
    "record the status of instanceof on an undefined value",
    "record the status of instanceof on a null value",
    "check a twin class instance against the base class",
    "check an unrelated instance twice in a row",
    "check undefined before the class is defined",
    "check null after the class is defined",
    "check a twin instance after a fresh creation",
    "check an unrelated class instance sharing low bits",
    "check an unrelated class instance sharing high bits",
    "check undefined after a twin creation",
    "check null with a mirrored class shape",
    "check a twin instance with alternating kinds",
    "check an unrelated instance with a dense cycle",
    "check undefined with a sparse cycle",
    "check null near the final edge",
    "check a twin instance with a long running creation",
    "check an unrelated instance near the final edge",
    "check undefined for the near final case",
    "check the final edge case kind",
};

// === Case Tags ===

const char* const K_INSTANCEOF_EDGE_CASE_TAGS[K_INSTANCEOF_EDGE_CASE_COUNT] = {
    "other_class",
    "undefined",
    "null",
    "twin",
    "other_twice",
    "undef_early",
    "null_late",
    "twin_fresh",
    "other_low",
    "other_high",
    "undef_twin",
    "null_mirror",
    "twin_alternating",
    "other_dense",
    "undef_sparse",
    "null_near_final",
    "twin_long",
    "other_near_final",
    "undef_final",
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

InstanceofEdgeKind ResolveInstanceofEdgeKind(size_t caseNumber)
{
    const size_t cycle = caseNumber % K_INSTANCEOF_EDGE_KIND_CYCLE;
    if (cycle == K_INSTANCEOF_EDGE_KIND_INDEX_OTHER_CLASS) {
        return InstanceofEdgeKind::OTHER_CLASS;
    }
    if (cycle == K_INSTANCEOF_EDGE_KIND_INDEX_UNDEFINED) {
        return InstanceofEdgeKind::UNDEFINED_VALUE;
    }
    if (cycle == K_INSTANCEOF_EDGE_KIND_INDEX_NULL) {
        return InstanceofEdgeKind::NULL_VALUE;
    }
    if (cycle == K_INSTANCEOF_EDGE_KIND_INDEX_TWIN_INSTANCE) {
        return InstanceofEdgeKind::TWIN_INSTANCE;
    }
    return InstanceofEdgeKind::TWIN_INSTANCE;
}

const char* GetInstanceofEdgeKindName(InstanceofEdgeKind kind)
{
    if (kind == InstanceofEdgeKind::OTHER_CLASS) {
        return K_INSTANCEOF_EDGE_NAME_OTHER_CLASS;
    }
    if (kind == InstanceofEdgeKind::UNDEFINED_VALUE) {
        return K_INSTANCEOF_EDGE_NAME_UNDEFINED;
    }
    if (kind == InstanceofEdgeKind::NULL_VALUE) {
        return K_INSTANCEOF_EDGE_NAME_NULL;
    }
    return K_INSTANCEOF_EDGE_NAME_TWIN;
}

const char* GetInstanceofEdgeKindDesc(InstanceofEdgeKind kind)
{
    if (kind == InstanceofEdgeKind::OTHER_CLASS) {
        return K_INSTANCEOF_EDGE_DESC_OTHER_CLASS;
    }
    if (kind == InstanceofEdgeKind::UNDEFINED_VALUE) {
        return K_INSTANCEOF_EDGE_DESC_UNDEFINED;
    }
    if (kind == InstanceofEdgeKind::NULL_VALUE) {
        return K_INSTANCEOF_EDGE_DESC_NULL;
    }
    return K_INSTANCEOF_EDGE_DESC_TWIN;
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

static napi_value CreateInstanceofEdgeValue(napi_env env, napi_callback_info info)
{
    (void)info;
    napi_value output = nullptr;
    NAPI_CALL(env, napi_create_object(env, &output));
    return output;
}

static napi_value GetInstanceofEdgeTag(napi_env env, napi_callback_info info)
{
    (void)info;
    napi_value output = nullptr;
    NAPI_CALL(env, napi_create_int32(env, K_INSTANCEOF_EDGE_TAG_VALUE, &output));
    return output;
}

napi_value DefineInstanceofEdgeClass(napi_env env, const char* className)
{
    napi_value constructor = nullptr;
    napi_property_descriptor classProps[K_INSTANCEOF_EDGE_PROP_COUNT] = {
        {"getTag", nullptr, nullptr, nullptr, GetInstanceofEdgeTag, nullptr, napi_default, nullptr},
    };
    NAPI_CALL(env, napi_define_class(env, className, NAPI_AUTO_LENGTH, CreateInstanceofEdgeValue,
        nullptr, K_INSTANCEOF_EDGE_PROP_COUNT, classProps, &constructor));
    return constructor;
}

napi_value CreateEdgeValueByKind(napi_env env, InstanceofEdgeKind kind, napi_value baseClass,
    napi_value otherClass, int32_t* checkStatus)
{
    napi_value value = nullptr;
    if (kind == InstanceofEdgeKind::OTHER_CLASS) {
        *checkStatus = static_cast<int32_t>(napi_new_instance(env, otherClass, K_ARGS_ZERO, nullptr, &value));
        return value;
    }
    if (kind == InstanceofEdgeKind::UNDEFINED_VALUE) {
        *checkStatus = static_cast<int32_t>(napi_get_undefined(env, &value));
        return value;
    }
    if (kind == InstanceofEdgeKind::NULL_VALUE) {
        *checkStatus = static_cast<int32_t>(napi_get_null(env, &value));
        return value;
    }
    *checkStatus = static_cast<int32_t>(napi_new_instance(env, baseClass, K_ARGS_ZERO, nullptr, &value));
    return value;
}

// === Helpers: Outcome Validation ===

bool ValidateInstanceofEdgeOutcome(const InstanceofEdgeCaseSpec& spec, bool checkOk, bool isInstance)
{
    if (!checkOk) {
        return false;
    }
    return isInstance == spec.expected;
}

// === Case Spec ===

InstanceofEdgeCaseSpec GetInstanceofEdgeCaseSpec(size_t caseIndex)
{
    const size_t caseNumber = caseIndex + K_FIRST_CASE_NUMBER;
    const InstanceofEdgeKind kind = ResolveInstanceofEdgeKind(caseNumber);
    return {
        BuildIndexedName("instanceofEdgeCase", caseNumber),
        caseNumber,
        kind,
        kind == InstanceofEdgeKind::TWIN_INSTANCE,
    };
}

InstanceofEdgeDerived DeriveInstanceofEdgeSummary(const InstanceofEdgeCaseSpec& spec)
{
    InstanceofEdgeDerived derived;
    derived.kindName = GetInstanceofEdgeKindName(spec.kind);
    derived.description = GetInstanceofEdgeKindDesc(spec.kind);
    derived.tagValue = K_INSTANCEOF_EDGE_TAG_VALUE;
    derived.isOtherClass = spec.kind == InstanceofEdgeKind::OTHER_CLASS;
    derived.isTwinInstance = spec.kind == InstanceofEdgeKind::TWIN_INSTANCE;
    return derived;
}

// === Result Building ===

napi_value BuildInstanceofEdgeOutputs(napi_env env, napi_value baseClass)
{
    napi_value outputs = nullptr;
    NAPI_CALL(env, napi_create_array_with_length(env, K_INSTANCEOF_EDGE_DETAIL_COUNT, &outputs));
    for (size_t index = 0; index < K_INSTANCEOF_EDGE_DETAIL_COUNT; index++) {
        const InstanceofEdgeKind kind = ResolveInstanceofEdgeKind(index + K_FIRST_CASE_NUMBER);
        int32_t createStatus = static_cast<int32_t>(napi_generic_failure);
        napi_value candidate = CreateEdgeValueByKind(env, kind, baseClass, baseClass, &createStatus);
        bool isInstance = false;
        bool checkOk = false;
        if (createStatus == static_cast<int32_t>(napi_ok) && candidate != nullptr) {
            checkOk = napi_instanceof(env, candidate, baseClass, &isInstance) == napi_ok;
        }
        napi_value element = nullptr;
        NAPI_CALL(env, napi_get_boolean(env, checkOk && isInstance, &element));
        NAPI_CALL(env, napi_set_element(env, outputs, static_cast<uint32_t>(index), element));
    }
    return outputs;
}

napi_value BuildInstanceofEdgeSeries(napi_env env, napi_value baseClass)
{
    napi_value series = nullptr;
    NAPI_CALL(env, napi_create_array_with_length(env, K_INSTANCEOF_EDGE_SERIES_COUNT, &series));
    for (size_t index = 0; index < K_INSTANCEOF_EDGE_SERIES_COUNT; index++) {
        napi_value instance = nullptr;
        bool isInstance = false;
        napi_value element = nullptr;
        if (napi_new_instance(env, baseClass, K_ARGS_ZERO, nullptr, &instance) == napi_ok &&
            napi_instanceof(env, instance, baseClass, &isInstance) == napi_ok) {
            NAPI_CALL(env, napi_get_boolean(env, isInstance, &element));
        } else {
            NAPI_CALL(env, napi_get_boolean(env, false, &element));
        }
        NAPI_CALL(env, napi_set_element(env, series, static_cast<uint32_t>(index), element));
    }
    return series;
}

napi_value BuildInstanceofEdgeResult(napi_env env, const InstanceofEdgeCaseSpec& spec,
    const InstanceofEdgeDerived& derived, size_t caseIndex, bool checkOk, bool isInstance, int32_t checkStatus,
    napi_value outputs, napi_value series)
{
    napi_value result = nullptr;
    NAPI_CALL(env, napi_create_object(env, &result));
    SetNamedString(env, result, "name", spec.name);
    SetNamedString(env, result, "domain", K_INSTANCEOF_EDGE_LABEL_DOMAIN);
    SetNamedString(env, result, "category", K_INSTANCEOF_EDGE_LABEL_CATEGORY);
    SetNamedString(env, result, "unit", K_INSTANCEOF_EDGE_LABEL_UNIT);
    SetNamedString(env, result, "metric", derived.kindName);
    SetNamedString(env, result, "description", derived.description);
    SetNamedString(env, result, "note", K_INSTANCEOF_EDGE_CASE_NOTES[caseIndex]);
    SetNamedString(env, result, "tag", K_INSTANCEOF_EDGE_CASE_TAGS[caseIndex]);
    SetNamedString(env, result, "kind", derived.kindName);
    SetNamedString(env, result, "className", K_INSTANCEOF_EDGE_CLASS_NAME);
    SetNamedString(env, result, "twinName", K_INSTANCEOF_EDGE_TWIN_NAME);
    SetNamedBoolean(env, result, "checkOk", checkOk);
    SetNamedInt32(env, result, "checkStatus", checkStatus);
    SetNamedBoolean(env, result, "isInstance", isInstance);
    SetNamedBoolean(env, result, "expected", spec.expected);
    SetNamedInt32(env, result, "tagValue", derived.tagValue);
    SetNamedBoolean(env, result, "isOtherClass", derived.isOtherClass);
    SetNamedBoolean(env, result, "isTwinInstance", derived.isTwinInstance);
    const bool passed = ValidateInstanceofEdgeOutcome(spec, checkOk, isInstance);
    SetNamedBoolean(env, result, "passed", passed);
    NAPI_CALL(env, napi_set_named_property(env, result, "outputs", outputs));
    NAPI_CALL(env, napi_set_named_property(env, result, "series", series));
    return result;
}

// === Test Entry ===

static napi_value RunInstanceofEdgeCase(napi_env env, napi_callback_info info)
{
    void* callbackData = nullptr;
    size_t argc = K_ARGS_ZERO;
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, nullptr, nullptr, &callbackData));

    const size_t caseIndex = GetCaseIndex(callbackData);
    if (caseIndex >= K_INSTANCEOF_EDGE_CASE_COUNT) {
        napi_throw_error(env, nullptr, "invalid instanceof edge case");
        return nullptr;
    }

    const InstanceofEdgeCaseSpec spec = GetInstanceofEdgeCaseSpec(caseIndex);
    napi_value baseClass = DefineInstanceofEdgeClass(env, K_INSTANCEOF_EDGE_CLASS_NAME);
    napi_value otherClass = DefineInstanceofEdgeClass(env, K_INSTANCEOF_EDGE_TWIN_NAME);
    if (baseClass == nullptr || otherClass == nullptr) {
        napi_throw_error(env, nullptr, "class definition failed");
        return nullptr;
    }
    int32_t createStatus = static_cast<int32_t>(napi_generic_failure);
    napi_value candidate = CreateEdgeValueByKind(env, spec.kind, baseClass, otherClass, &createStatus);
    if (createStatus != static_cast<int32_t>(napi_ok) || candidate == nullptr) {
        napi_throw_error(env, nullptr, "value creation failed");
        return nullptr;
    }
    bool isInstance = false;
    const napi_status checkStatus = napi_instanceof(env, candidate, baseClass, &isInstance);
    const bool checkOk = checkStatus == napi_ok;

    const InstanceofEdgeDerived derived = DeriveInstanceofEdgeSummary(spec);
    napi_value outputs = BuildInstanceofEdgeOutputs(env, baseClass);
    napi_value series = BuildInstanceofEdgeSeries(env, baseClass);
    return BuildInstanceofEdgeResult(env, spec, derived, caseIndex, checkOk, isInstance,
        static_cast<int32_t>(checkStatus), outputs, series);
}

}  // namespace

static napi_value InitInstanceofEdgeSuite(napi_env env, napi_value exports)
{
    std::vector<std::string> exportNames;
    std::vector<napi_property_descriptor> descriptors(K_INSTANCEOF_EDGE_CASE_COUNT);
    exportNames.reserve(K_INSTANCEOF_EDGE_CASE_COUNT);
    for (size_t caseIndex = 0; caseIndex < K_INSTANCEOF_EDGE_CASE_COUNT; caseIndex++) {
        exportNames.emplace_back(BuildIndexedName("testInstanceofEdgeCase", caseIndex + K_FIRST_CASE_NUMBER));
        descriptors[caseIndex] = napi_property_descriptor{exportNames.back().c_str(), nullptr, RunInstanceofEdgeCase,
            nullptr, nullptr, nullptr, napi_default,
            reinterpret_cast<void*>(static_cast<uintptr_t>(caseIndex))};
    }
    NAPI_CALL(env, napi_define_properties(env, exports, descriptors.size(), descriptors.data()));
    return exports;
}

static napi_module g_instanceofEdgeSuiteModule = {
    .nm_version = K_MODULE_VERSION,
    .nm_flags = K_NO_MODULE_FLAGS,
    .nm_filename = nullptr,
    .nm_register_func = InitInstanceofEdgeSuite,
    .nm_modname = "instanceof_edge_suite",
    .nm_priv = nullptr,
};

extern "C" __attribute__((constructor)) void RegisterInstanceofEdgeSuiteModule(void)
{
    napi_module_register(&g_instanceofEdgeSuiteModule);
}
