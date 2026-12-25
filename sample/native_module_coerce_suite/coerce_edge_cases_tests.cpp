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
constexpr size_t K_COERCE_EDGE_CASE_COUNT = 20;
constexpr size_t K_FIRST_CASE_NUMBER = 1;
constexpr int K_CASE_NUMBER_WIDTH = 2;

// --- Action Cycle ---
constexpr size_t K_COERCE_EDGE_ACTION_CYCLE = 3;
constexpr size_t K_COERCE_EDGE_ACTION_INDEX_BOOL = 0;
constexpr size_t K_COERCE_EDGE_ACTION_INDEX_NUMBER = 1;
constexpr size_t K_COERCE_EDGE_ACTION_INDEX_STRING = 2;

// --- Coerce Edge Domain ---
constexpr int32_t K_COERCE_EDGE_EVEN_REMAINDER = 0;
constexpr double K_COERCE_EDGE_DOUBLE_ZERO = 0.0;
const char* const K_COERCE_EDGE_TEXT_EMPTY = "";
const char* const K_COERCE_EDGE_TEXT_NEGATIVE = "-7";
const char* const K_COERCE_EDGE_TEXT_LEADING_ZERO = "007";
const char* const K_COERCE_EDGE_TEXT_SPACES = "   ";
const char* const K_COERCE_EDGE_TEXT_HEXLIKE = "0x1F";

// --- Detail Count ---
constexpr size_t K_COERCE_EDGE_DETAIL_COUNT = 6;

// --- Coerce Edge Labels ---
const char* const K_COERCE_EDGE_LABEL_DOMAIN = "type_conversion";
const char* const K_COERCE_EDGE_LABEL_CATEGORY = "coerce_edge";
const char* const K_COERCE_EDGE_NAME_TO_BOOL = "to_bool";
const char* const K_COERCE_EDGE_NAME_TO_NUMBER = "to_number";
const char* const K_COERCE_EDGE_NAME_TO_STRING = "to_string";
const char* const K_COERCE_EDGE_DESC_TO_BOOL = "coerce an edge value into a boolean";
const char* const K_COERCE_EDGE_DESC_TO_NUMBER = "coerce an edge text into a number or record failure";
const char* const K_COERCE_EDGE_DESC_TO_STRING = "coerce an edge value into a string";

// --- Type Labels ---
const char* const K_COERCE_EDGE_TYPE_NUMBER = "number";
const char* const K_COERCE_EDGE_TYPE_STRING = "string";
const char* const K_COERCE_EDGE_TYPE_BOOLEAN = "boolean";
const char* const K_COERCE_EDGE_TYPE_UNDEFINED = "undefined";
const char* const K_COERCE_EDGE_TYPE_NULL = "null";
const char* const K_COERCE_EDGE_TYPE_OTHER = "other";

// --- Module Configuration ---
constexpr uint32_t K_MODULE_VERSION = 1;
constexpr uint32_t K_NO_MODULE_FLAGS = 0;

// === Types ===

enum class CoerceEdgeAction {
    TO_BOOL,
    TO_NUMBER,
    TO_STRING,
};

struct CoerceEdgeCaseSpec {
    std::string name;
    size_t caseNumber;
    CoerceEdgeAction action;
    std::string inputText;
    bool expectedOk;
    bool expectedBool;
};

struct CoerceEdgeDerived {
    std::string actionName;
    std::string description;
    std::string inputTypeName;
};

// === Case Notes ===

const char* const K_COERCE_EDGE_CASE_NOTES[K_COERCE_EDGE_CASE_COUNT] = {
    "coerce an empty string into a boolean",
    "coerce a negative text into a number",
    "coerce a zero text into a boolean",
    "coerce a hex like text into a number and record failure",
    "coerce a spaces only text into a boolean",
    "coerce a leading zero text into a number",
    "coerce the empty string into a string result",
    "coerce a negative text into a boolean",
    "coerce a hex like text into a boolean",
    "coerce a spaces only text into a number and record failure",
    "coerce a leading zero text into a string",
    "coerce a zero text into a string",
    "coerce the empty string into a number and record failure",
    "coerce a negative text into a string",
    "coerce a spaces only text into a string",
    "coerce a hex like text into a string",
    "coerce a leading zero text into a boolean",
    "coerce a zero text into a number",
    "coerce the spaces text into a boolean",
    "coerce the final edge text value",
};

// === Case Tags ===

const char* const K_COERCE_EDGE_CASE_TAGS[K_COERCE_EDGE_CASE_COUNT] = {
    "empty_bool",
    "negative_number",
    "zero_bool",
    "hexlike_number",
    "spaces_bool",
    "leading_zero_number",
    "empty_string",
    "negative_bool",
    "hexlike_bool",
    "spaces_number",
    "leading_zero_string",
    "zero_string",
    "empty_number",
    "negative_string",
    "spaces_string",
    "hexlike_string",
    "leading_zero_bool",
    "zero_number",
    "spaces_bool_repeat",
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

CoerceEdgeAction ResolveCoerceEdgeAction(size_t caseNumber)
{
    const size_t cycle = caseNumber % K_COERCE_EDGE_ACTION_CYCLE;
    if (cycle == K_COERCE_EDGE_ACTION_INDEX_BOOL) {
        return CoerceEdgeAction::TO_BOOL;
    }
    if (cycle == K_COERCE_EDGE_ACTION_INDEX_NUMBER) {
        return CoerceEdgeAction::TO_NUMBER;
    }
    if (cycle == K_COERCE_EDGE_ACTION_INDEX_STRING) {
        return CoerceEdgeAction::TO_STRING;
    }
    return CoerceEdgeAction::TO_BOOL;
}

const char* GetCoerceEdgeActionName(CoerceEdgeAction action)
{
    if (action == CoerceEdgeAction::TO_NUMBER) {
        return K_COERCE_EDGE_NAME_TO_NUMBER;
    }
    if (action == CoerceEdgeAction::TO_STRING) {
        return K_COERCE_EDGE_NAME_TO_STRING;
    }
    return K_COERCE_EDGE_NAME_TO_BOOL;
}

const char* GetCoerceEdgeActionDesc(CoerceEdgeAction action)
{
    if (action == CoerceEdgeAction::TO_NUMBER) {
        return K_COERCE_EDGE_DESC_TO_NUMBER;
    }
    if (action == CoerceEdgeAction::TO_STRING) {
        return K_COERCE_EDGE_DESC_TO_STRING;
    }
    return K_COERCE_EDGE_DESC_TO_BOOL;
}

const char* GetCoerceEdgeTypeName(napi_valuetype type)
{
    if (type == napi_number) {
        return K_COERCE_EDGE_TYPE_NUMBER;
    }
    if (type == napi_string) {
        return K_COERCE_EDGE_TYPE_STRING;
    }
    if (type == napi_boolean) {
        return K_COERCE_EDGE_TYPE_BOOLEAN;
    }
    if (type == napi_undefined) {
        return K_COERCE_EDGE_TYPE_UNDEFINED;
    }
    if (type == napi_null) {
        return K_COERCE_EDGE_TYPE_NULL;
    }
    return K_COERCE_EDGE_TYPE_OTHER;
}

const char* ResolveCoerceEdgeText(size_t caseNumber)
{
    const size_t cycle = caseNumber % K_COERCE_EDGE_DETAIL_COUNT;
    if (cycle == K_COERCE_EDGE_EVEN_REMAINDER) {
        return K_COERCE_EDGE_TEXT_EMPTY;
    }
    if (cycle == K_COERCE_EDGE_ACTION_INDEX_NUMBER) {
        return K_COERCE_EDGE_TEXT_NEGATIVE;
    }
    if (cycle == K_COERCE_EDGE_ACTION_INDEX_STRING) {
        return K_COERCE_EDGE_TEXT_LEADING_ZERO;
    }
    if (cycle == K_COERCE_EDGE_ACTION_INDEX_BOOL) {
        return K_COERCE_EDGE_TEXT_SPACES;
    }
    return K_COERCE_EDGE_TEXT_HEXLIKE;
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

napi_value ApplyCoerceEdgeAction(napi_env env, napi_value value, CoerceEdgeAction action, bool* ok)
{
    napi_value result = nullptr;
    napi_status status = napi_generic_failure;
    if (action == CoerceEdgeAction::TO_BOOL) {
        status = napi_coerce_to_bool(env, value, &result);
    } else if (action == CoerceEdgeAction::TO_NUMBER) {
        status = napi_coerce_to_number(env, value, &result);
    } else {
        status = napi_coerce_to_string(env, value, &result);
    }
    *ok = status == napi_ok;
    return result;
}

// === Helpers: Outcome Validation ===

bool ValidateCoerceEdgeOutcome(const CoerceEdgeCaseSpec& spec, bool coerceOk, bool boolValue)
{
    if (spec.action != CoerceEdgeAction::TO_BOOL) {
        return coerceOk == spec.expectedOk;
    }
    return coerceOk == spec.expectedOk && boolValue == spec.expectedBool;
}

// === Case Spec ===

CoerceEdgeCaseSpec GetCoerceEdgeCaseSpec(size_t caseIndex)
{
    const size_t caseNumber = caseIndex + K_FIRST_CASE_NUMBER;
    const CoerceEdgeAction action = ResolveCoerceEdgeAction(caseNumber);
    const std::string inputText = ResolveCoerceEdgeText(caseNumber);
    const bool expectedOk = true;
    const bool expectedBool = !inputText.empty();
    return {
        BuildIndexedName("coerceEdgeCase", caseNumber),
        caseNumber,
        action,
        inputText,
        expectedOk,
        expectedBool,
    };
}

CoerceEdgeDerived DeriveCoerceEdgeSummary(const CoerceEdgeCaseSpec& spec)
{
    CoerceEdgeDerived derived;
    derived.actionName = GetCoerceEdgeActionName(spec.action);
    derived.description = GetCoerceEdgeActionDesc(spec.action);
    derived.inputTypeName = K_COERCE_EDGE_TYPE_STRING;
    return derived;
}

// === Result Building ===

napi_value BuildCoerceEdgeResult(napi_env env, const CoerceEdgeCaseSpec& spec, const CoerceEdgeDerived& derived,
    size_t caseIndex, bool coerceOk, bool boolValue, double numberValue, const std::string& textValue,
    int32_t coerceStatus)
{
    napi_value result = nullptr;
    NAPI_CALL(env, napi_create_object(env, &result));
    SetNamedString(env, result, "name", spec.name);
    SetNamedString(env, result, "domain", K_COERCE_EDGE_LABEL_DOMAIN);
    SetNamedString(env, result, "category", K_COERCE_EDGE_LABEL_CATEGORY);
    SetNamedString(env, result, "metric", derived.actionName);
    SetNamedString(env, result, "description", derived.description);
    SetNamedString(env, result, "note", K_COERCE_EDGE_CASE_NOTES[caseIndex]);
    SetNamedString(env, result, "tag", K_COERCE_EDGE_CASE_TAGS[caseIndex]);
    SetNamedString(env, result, "inputText", spec.inputText);
    SetNamedString(env, result, "inputType", derived.inputTypeName);
    SetNamedInt32(env, result, "coerceStatus", coerceStatus);
    SetNamedBoolean(env, result, "coerceOk", coerceOk);
    SetNamedBoolean(env, result, "boolValue", boolValue);
    SetNamedDouble(env, result, "numberValue", numberValue);
    SetNamedString(env, result, "textValue", textValue);
    const bool passed = ValidateCoerceEdgeOutcome(spec, coerceOk, boolValue);
    SetNamedBoolean(env, result, "passed", passed);
    return result;
}

// === Test Entry ===

static napi_value RunCoerceEdgeCase(napi_env env, napi_callback_info info)
{
    void* callbackData = nullptr;
    size_t argc = K_ARGS_ONE;
    napi_value args[K_ARGS_ONE] = {nullptr};
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, args, nullptr, &callbackData));

    const size_t caseIndex = GetCaseIndex(callbackData);
    if (caseIndex >= K_COERCE_EDGE_CASE_COUNT) {
        napi_throw_error(env, nullptr, "invalid coerce edge case");
        return nullptr;
    }
    if (argc < K_ARGS_ONE) {
        napi_throw_type_error(env, nullptr, "one string argument is required");
        return nullptr;
    }
    std::string text;
    if (!ReadStringUtf8(env, args[K_ARG_INDEX_FIRST], "value must be a string", &text)) {
        return nullptr;
    }

    const CoerceEdgeCaseSpec spec = GetCoerceEdgeCaseSpec(caseIndex);
    CoerceEdgeDerived derived = DeriveCoerceEdgeSummary(spec);
    napi_valuetype inputType = napi_undefined;
    NAPI_CALL(env, napi_typeof(env, args[K_ARG_INDEX_FIRST], &inputType));
    derived.inputTypeName = GetCoerceEdgeTypeName(inputType);

    bool coerceOk = false;
    napi_value coerced = ApplyCoerceEdgeAction(env, args[K_ARG_INDEX_FIRST], spec.action, &coerceOk);
    const int32_t coerceStatus = coerceOk ? static_cast<int32_t>(napi_ok) : static_cast<int32_t>(napi_generic_failure);
    bool boolValue = false;
    double numberValue = K_COERCE_EDGE_DOUBLE_ZERO;
    std::string textValue;
    if (coerceOk && coerced != nullptr) {
        if (spec.action == CoerceEdgeAction::TO_BOOL) {
            if (!ReadBoolean(env, coerced, "coerced boolean is invalid", &boolValue)) {
                return nullptr;
            }
        } else if (spec.action == CoerceEdgeAction::TO_NUMBER) {
            if (!ReadDouble(env, coerced, "coerced number is invalid", &numberValue)) {
                return nullptr;
            }
        } else {
            if (!ReadStringUtf8(env, coerced, "coerced string is invalid", &textValue)) {
                return nullptr;
            }
        }
    }

    return BuildCoerceEdgeResult(env, spec, derived, caseIndex, coerceOk, boolValue, numberValue, textValue,
        coerceStatus);
}

}  // namespace

static napi_value InitCoerceEdgeSuite(napi_env env, napi_value exports)
{
    std::vector<std::string> exportNames;
    std::vector<napi_property_descriptor> descriptors(K_COERCE_EDGE_CASE_COUNT);
    exportNames.reserve(K_COERCE_EDGE_CASE_COUNT);
    for (size_t caseIndex = 0; caseIndex < K_COERCE_EDGE_CASE_COUNT; caseIndex++) {
        exportNames.emplace_back(BuildIndexedName("testCoerceEdgeCase", caseIndex + K_FIRST_CASE_NUMBER));
        descriptors[caseIndex] = napi_property_descriptor{exportNames.back().c_str(), nullptr, RunCoerceEdgeCase,
            nullptr, nullptr, nullptr, napi_default,
            reinterpret_cast<void*>(static_cast<uintptr_t>(caseIndex))};
    }
    NAPI_CALL(env, napi_define_properties(env, exports, descriptors.size(), descriptors.data()));
    return exports;
}

static napi_module g_coerceEdgeSuiteModule = {
    .nm_version = K_MODULE_VERSION,
    .nm_flags = K_NO_MODULE_FLAGS,
    .nm_filename = nullptr,
    .nm_register_func = InitCoerceEdgeSuite,
    .nm_modname = "coerce_edge_suite",
    .nm_priv = nullptr,
};

extern "C" __attribute__((constructor)) void RegisterCoerceEdgeSuiteModule(void)
{
    napi_module_register(&g_coerceEdgeSuiteModule);
}
