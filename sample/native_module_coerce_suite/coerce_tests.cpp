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
constexpr size_t K_COERCE_CASE_COUNT = 20;
constexpr size_t K_FIRST_CASE_NUMBER = 1;
constexpr int K_CASE_NUMBER_WIDTH = 2;

// --- Action Cycle ---
constexpr size_t K_COERCE_ACTION_CYCLE = 3;
constexpr size_t K_COERCE_ACTION_INDEX_BOOL = 0;
constexpr size_t K_COERCE_ACTION_INDEX_NUMBER = 1;
constexpr size_t K_COERCE_ACTION_INDEX_STRING = 2;

// --- Coerce Domain ---
constexpr int32_t K_COERCE_VALUE_BASE = 2;
constexpr int32_t K_COERCE_VALUE_STEP = 5;
constexpr int32_t K_COERCE_EVEN_REMAINDER = 0;
constexpr int32_t K_COERCE_SAMPLE_OFFSET = 1;
constexpr double K_COERCE_DOUBLE_ZERO = 0.0;

// --- Detail Count ---
constexpr size_t K_COERCE_DETAIL_COUNT = 6;

// --- Coerce Labels ---
const char* const K_COERCE_LABEL_DOMAIN = "type_conversion";
const char* const K_COERCE_LABEL_CATEGORY = "coerce";
const char* const K_COERCE_NAME_TO_BOOL = "to_bool";
const char* const K_COERCE_NAME_TO_NUMBER = "to_number";
const char* const K_COERCE_NAME_TO_STRING = "to_string";
const char* const K_COERCE_DESC_TO_BOOL = "coerce a javascript value into a boolean";
const char* const K_COERCE_DESC_TO_NUMBER = "coerce a javascript value into a number";
const char* const K_COERCE_DESC_TO_STRING = "coerce a javascript value into a string";

// --- Type Labels ---
const char* const K_COERCE_TYPE_NUMBER = "number";
const char* const K_COERCE_TYPE_STRING = "string";
const char* const K_COERCE_TYPE_BOOLEAN = "boolean";
const char* const K_COERCE_TYPE_UNDEFINED = "undefined";
const char* const K_COERCE_TYPE_NULL = "null";
const char* const K_COERCE_TYPE_OTHER = "other";

// --- Text Prefix ---
const char* const K_COERCE_TEXT_PREFIX = "value_";

// --- Module Configuration ---
constexpr uint32_t K_MODULE_VERSION = 1;
constexpr uint32_t K_NO_MODULE_FLAGS = 0;

// === Types ===

enum class CoerceAction {
    TO_BOOL,
    TO_NUMBER,
    TO_STRING,
};

struct CoerceCaseSpec {
    std::string name;
    size_t caseNumber;
    CoerceAction action;
    bool expectedBool;
    int32_t expectedNumber;
    std::string expectedString;
};

struct CoerceDerived {
    std::string actionName;
    std::string description;
    std::string inputTypeName;
};

// === Case Notes ===

const char* const K_COERCE_CASE_NOTES[K_COERCE_CASE_COUNT] = {
    "coerce the base value into a boolean",
    "coerce the base value into a number",
    "coerce the base value into a string",
    "coerce a value with a small step applied",
    "coerce a value after a boolean flip",
    "coerce a value with a double step applied",
    "coerce a value near the small edge",
    "coerce a value near a wide spread",
    "coerce a value from a mirrored pair",
    "coerce a value after a double increment",
    "coerce a value that shares low bits",
    "coerce a value that shares high bits",
    "coerce a value from a mixed pattern",
    "coerce a value with a dense sample set",
    "coerce a value with a sparse sample set",
    "coerce a value from an alternating pattern",
    "coerce a value from a repeating pattern",
    "coerce a value with a long tail",
    "coerce a value near the final edge",
    "coerce the value for the final case",
};

// === Case Tags ===

const char* const K_COERCE_CASE_TAGS[K_COERCE_CASE_COUNT] = {
    "base",
    "to_number",
    "to_string",
    "small_step",
    "boolean_flip",
    "double_step",
    "small_edge",
    "wide_spread",
    "mirror",
    "double_increment",
    "shared_low",
    "shared_high",
    "mixed",
    "dense",
    "sparse",
    "alternating",
    "repeating",
    "long_tail",
    "final_edge",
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

// === Helpers: Action & Type Resolution ===

CoerceAction ResolveCoerceAction(size_t caseNumber)
{
    const size_t cycle = caseNumber % K_COERCE_ACTION_CYCLE;
    if (cycle == K_COERCE_ACTION_INDEX_BOOL) {
        return CoerceAction::TO_BOOL;
    }
    if (cycle == K_COERCE_ACTION_INDEX_NUMBER) {
        return CoerceAction::TO_NUMBER;
    }
    if (cycle == K_COERCE_ACTION_INDEX_STRING) {
        return CoerceAction::TO_STRING;
    }
    return CoerceAction::TO_BOOL;
}

const char* GetCoerceActionName(CoerceAction action)
{
    if (action == CoerceAction::TO_NUMBER) {
        return K_COERCE_NAME_TO_NUMBER;
    }
    if (action == CoerceAction::TO_STRING) {
        return K_COERCE_NAME_TO_STRING;
    }
    return K_COERCE_NAME_TO_BOOL;
}

const char* GetCoerceActionDesc(CoerceAction action)
{
    if (action == CoerceAction::TO_NUMBER) {
        return K_COERCE_DESC_TO_NUMBER;
    }
    if (action == CoerceAction::TO_STRING) {
        return K_COERCE_DESC_TO_STRING;
    }
    return K_COERCE_DESC_TO_BOOL;
}

const char* GetCoerceTypeName(napi_valuetype type)
{
    if (type == napi_number) {
        return K_COERCE_TYPE_NUMBER;
    }
    if (type == napi_string) {
        return K_COERCE_TYPE_STRING;
    }
    if (type == napi_boolean) {
        return K_COERCE_TYPE_BOOLEAN;
    }
    if (type == napi_undefined) {
        return K_COERCE_TYPE_UNDEFINED;
    }
    if (type == napi_null) {
        return K_COERCE_TYPE_NULL;
    }
    return K_COERCE_TYPE_OTHER;
}

// === Helpers: Value Reading ===

bool ReadDouble(napi_env env, napi_value value, const char* message, double* result)
{
    napi_valuetype type = napi_undefined;
    if (napi_typeof(env, value, &type) != napi_ok) {
        return false;
    }
    if (type != napi_number) {
        napi_throw_type_error(env, nullptr, message);
        return false;
    }
    return napi_get_value_double(env, value, result) == napi_ok;
}

bool ReadBoolean(napi_env env, napi_value value, const char* message, bool* result)
{
    napi_valuetype type = napi_undefined;
    if (napi_typeof(env, value, &type) != napi_ok) {
        return false;
    }
    if (type != napi_boolean) {
        napi_throw_type_error(env, nullptr, message);
        return false;
    }
    return napi_get_value_bool(env, value, result) == napi_ok;
}

bool ReadStringUtf8(napi_env env, napi_value value, const char* message, std::string* result)
{
    napi_valuetype type = napi_undefined;
    if (napi_typeof(env, value, &type) != napi_ok) {
        return false;
    }
    if (type != napi_string) {
        napi_throw_type_error(env, nullptr, message);
        return false;
    }
    size_t length = 0;
    if (napi_get_value_string_utf8(env, value, nullptr, 0, &length) != napi_ok) {
        return false;
    }
    std::string buffer;
    buffer.resize(length);
    if (length > 0 && napi_get_value_string_utf8(env, value, &buffer[0], length + 1, &length) != napi_ok) {
        return false;
    }
    *result = buffer;
    return true;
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

bool SetNamedDouble(napi_env env, napi_value object, const char* name, double value)
{
    napi_value napiValue = nullptr;
    if (napi_create_double(env, value, &napiValue) != napi_ok) {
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

napi_value ApplyCoerceAction(napi_env env, napi_value value, CoerceAction action, bool* ok)
{
    napi_value result = nullptr;
    napi_status status = napi_generic_failure;
    if (action == CoerceAction::TO_BOOL) {
        status = napi_coerce_to_bool(env, value, &result);
    } else if (action == CoerceAction::TO_NUMBER) {
        status = napi_coerce_to_number(env, value, &result);
    } else {
        status = napi_coerce_to_string(env, value, &result);
    }
    *ok = status == napi_ok;
    return result;
}

bool ExtractCoercedValue(napi_env env, napi_value coerced, CoerceAction action, bool* boolValue,
    double* numberValue, std::string* textValue)
{
    if (action == CoerceAction::TO_BOOL) {
        return ReadBoolean(env, coerced, "coerced boolean is invalid", boolValue);
    }
    if (action == CoerceAction::TO_NUMBER) {
        return ReadDouble(env, coerced, "coerced number is invalid", numberValue);
    }
    return ReadStringUtf8(env, coerced, "coerced string is invalid", textValue);
}

std::string BuildCoerceTextValue(int32_t caseNumber)
{
    return K_COERCE_TEXT_PREFIX + std::to_string(caseNumber);
}

// === Helpers: Outcome Validation ===

bool ValidateCoerceOutcome(const CoerceCaseSpec& spec, bool boolValue, double numberValue, const std::string& textValue)
{
    if (spec.action == CoerceAction::TO_BOOL) {
        return boolValue == spec.expectedBool;
    }
    if (spec.action == CoerceAction::TO_NUMBER) {
        return numberValue == static_cast<double>(spec.expectedNumber);
    }
    return textValue == spec.expectedString;
}

// === Case Spec ===

CoerceCaseSpec GetCoerceCaseSpec(size_t caseIndex)
{
    const size_t caseNumber = caseIndex + K_FIRST_CASE_NUMBER;
    const int32_t value = K_COERCE_VALUE_BASE + static_cast<int32_t>(caseNumber) * K_COERCE_VALUE_STEP;
    const bool expectedBool = (caseNumber % K_COERCE_ACTION_CYCLE) == K_COERCE_EVEN_REMAINDER;
    return {
        BuildIndexedName("coerceCase", caseNumber),
        caseNumber,
        ResolveCoerceAction(caseNumber),
        expectedBool,
        value,
        BuildCoerceTextValue(value),
    };
}

CoerceDerived DeriveCoerceSummary(const CoerceCaseSpec& spec)
{
    CoerceDerived derived;
    derived.actionName = GetCoerceActionName(spec.action);
    derived.description = GetCoerceActionDesc(spec.action);
    return derived;
}

// === Result Building ===

napi_value BuildCoerceOutputs(napi_env env, int32_t value)
{
    napi_value outputs = nullptr;
    NAPI_CALL(env, napi_create_array_with_length(env, K_COERCE_DETAIL_COUNT, &outputs));
    for (size_t index = 0; index < K_COERCE_DETAIL_COUNT; index++) {
        const int32_t sample = value + static_cast<int32_t>(index) * K_COERCE_SAMPLE_OFFSET;
        napi_value element = nullptr;
        NAPI_CALL(env, napi_create_int32(env, sample, &element));
        NAPI_CALL(env, napi_set_element(env, outputs, static_cast<uint32_t>(index), element));
    }
    return outputs;
}

napi_value BuildCoerceResult(napi_env env, const CoerceCaseSpec& spec, const CoerceDerived& derived,
    size_t caseIndex, bool boolValue, double numberValue, const std::string& textValue, napi_value outputs)
{
    napi_value result = nullptr;
    NAPI_CALL(env, napi_create_object(env, &result));
    SetNamedString(env, result, "name", spec.name);
    SetNamedString(env, result, "domain", K_COERCE_LABEL_DOMAIN);
    SetNamedString(env, result, "category", K_COERCE_LABEL_CATEGORY);
    SetNamedString(env, result, "metric", derived.actionName);
    SetNamedString(env, result, "description", derived.description);
    SetNamedString(env, result, "note", K_COERCE_CASE_NOTES[caseIndex]);
    SetNamedString(env, result, "tag", K_COERCE_CASE_TAGS[caseIndex]);
    SetNamedString(env, result, "inputType", derived.inputTypeName);
    SetNamedBoolean(env, result, "boolValue", boolValue);
    SetNamedDouble(env, result, "numberValue", numberValue);
    SetNamedString(env, result, "textValue", textValue);
    SetNamedBoolean(env, result, "expectedBool", spec.expectedBool);
    SetNamedInt32(env, result, "expectedNumber", spec.expectedNumber);
    SetNamedString(env, result, "expectedString", spec.expectedString);
    const bool passed = ValidateCoerceOutcome(spec, boolValue, numberValue, textValue);
    SetNamedBoolean(env, result, "passed", passed);
    NAPI_CALL(env, napi_set_named_property(env, result, "outputs", outputs));
    return result;
}

// === Test Entry ===

static napi_value RunCoerceCase(napi_env env, napi_callback_info info)
{
    void* callbackData = nullptr;
    size_t argc = K_ARGS_ONE;
    napi_value args[K_ARGS_ONE] = {nullptr};
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, args, nullptr, &callbackData));

    const size_t caseIndex = GetCaseIndex(callbackData);
    if (caseIndex >= K_COERCE_CASE_COUNT) {
        napi_throw_error(env, nullptr, "invalid coerce case");
        return nullptr;
    }
    if (argc < K_ARGS_ONE) {
        napi_throw_type_error(env, nullptr, "one argument is required");
        return nullptr;
    }

    const CoerceCaseSpec spec = GetCoerceCaseSpec(caseIndex);
    napi_valuetype inputType = napi_undefined;
    NAPI_CALL(env, napi_typeof(env, args[K_ARG_INDEX_FIRST], &inputType));
    CoerceDerived derived = DeriveCoerceSummary(spec);
    derived.inputTypeName = GetCoerceTypeName(inputType);

    bool coerceOk = false;
    napi_value coerced = ApplyCoerceAction(env, args[K_ARG_INDEX_FIRST], spec.action, &coerceOk);
    if (!coerceOk || coerced == nullptr) {
        napi_throw_error(env, nullptr, "coerce action failed");
        return nullptr;
    }
    bool boolValue = false;
    double numberValue = K_COERCE_DOUBLE_ZERO;
    std::string textValue;
    if (!ExtractCoercedValue(env, coerced, spec.action, &boolValue, &numberValue, &textValue)) {
        return nullptr;
    }

    napi_value outputs = BuildCoerceOutputs(env, spec.expectedNumber);
    return BuildCoerceResult(env, spec, derived, caseIndex, boolValue, numberValue, textValue, outputs);
}

}  // namespace

static napi_value InitCoerceSuite(napi_env env, napi_value exports)
{
    std::vector<std::string> exportNames;
    std::vector<napi_property_descriptor> descriptors(K_COERCE_CASE_COUNT);
    exportNames.reserve(K_COERCE_CASE_COUNT);
    for (size_t caseIndex = 0; caseIndex < K_COERCE_CASE_COUNT; caseIndex++) {
        exportNames.emplace_back(BuildIndexedName("testCoerceCase", caseIndex + K_FIRST_CASE_NUMBER));
        descriptors[caseIndex] = napi_property_descriptor{exportNames.back().c_str(), nullptr, RunCoerceCase,
            nullptr, nullptr, nullptr, napi_default,
            reinterpret_cast<void*>(static_cast<uintptr_t>(caseIndex))};
    }
    NAPI_CALL(env, napi_define_properties(env, exports, descriptors.size(), descriptors.data()));
    return exports;
}

static napi_module g_coerceSuiteModule = {
    .nm_version = K_MODULE_VERSION,
    .nm_flags = K_NO_MODULE_FLAGS,
    .nm_filename = nullptr,
    .nm_register_func = InitCoerceSuite,
    .nm_modname = "coerce_suite",
    .nm_priv = nullptr,
};

extern "C" __attribute__((constructor)) void RegisterCoerceSuiteModule(void)
{
    napi_module_register(&g_coerceSuiteModule);
}
