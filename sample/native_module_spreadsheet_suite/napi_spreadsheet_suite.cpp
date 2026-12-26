/**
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

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "napi/native_node_api.h"
#include "spreadsheet_suite_common.h"

bool ExtractStringArg(napi_env env, napi_value value, std::string& result)
{
    napi_valuetype type = napi_undefined;
    NAPI_CALL_BASE(env, napi_typeof(env, value, &type), false);
    if (type != napi_string) {
        napi_throw_error(env, nullptr, "Argument must be a string");
        return false;
    }

    size_t length = 0;
    NAPI_CALL_BASE(env, napi_get_value_string_utf8(env, value, nullptr, 0, &length), false);
    if (length > SHEET_INPUT_MAX_LENGTH) {
        napi_throw_error(env, nullptr, "String exceeds maximum length");
        return false;
    }

    result.assign(length + SHEET_STRING_NUL_SIZE, '\0');
    size_t copied = 0;
    NAPI_CALL_BASE(env, napi_get_value_string_utf8(env, value, &result[0], length + SHEET_STRING_NUL_SIZE, &copied),
                   false);
    result.resize(copied);
    return true;
}

bool ExtractInt32Arg(napi_env env, napi_value value, int32_t& result)
{
    napi_valuetype type = napi_undefined;
    NAPI_CALL_BASE(env, napi_typeof(env, value, &type), false);
    if (type != napi_number) {
        napi_throw_error(env, nullptr, "Argument must be a number");
        return false;
    }

    double number = 0.0;
    NAPI_CALL_BASE(env, napi_get_value_double(env, value, &number), false);
    if (!std::isfinite(number) || std::floor(number) != number) {
        napi_throw_error(env, nullptr, "Argument must be a finite integer");
        return false;
    }
    if (number < static_cast<double>(SHEET_MIN_INT_ARG) || number > static_cast<double>(SHEET_MAX_INT_ARG)) {
        napi_throw_error(env, nullptr, "Argument is out of the supported integer range");
        return false;
    }

    result = static_cast<int32_t>(number);
    return true;
}

bool ExtractInt32ArrayArg(napi_env env, napi_value value, std::vector<int32_t>& result)
{
    bool isArray = false;
    NAPI_CALL_BASE(env, napi_is_array(env, value, &isArray), false);
    if (!isArray) {
        napi_throw_error(env, nullptr, "Argument must be an array");
        return false;
    }

    uint32_t length = 0;
    NAPI_CALL_BASE(env, napi_get_array_length(env, value, &length), false);
    if (length > static_cast<uint32_t>(SHEET_MAX_LIST_LENGTH)) {
        napi_throw_error(env, nullptr, "Array exceeds maximum length");
        return false;
    }

    result.clear();
    result.reserve(length);
    for (uint32_t i = SHEET_UINT32_INDEX_ZERO; i < length; ++i) {
        napi_value element = nullptr;
        NAPI_CALL_BASE(env, napi_get_element(env, value, i, &element), false);
        int32_t number = 0;
        if (!ExtractInt32Arg(env, element, number)) {
            return false;
        }
        result.push_back(number);
    }
    return true;
}

napi_value CreateStringValue(napi_env env, const std::string& text)
{
    napi_value result = nullptr;
    NAPI_CALL(env, napi_create_string_utf8(env, text.c_str(), text.size(), &result));
    return result;
}

napi_value CreateInt32Value(napi_env env, int32_t value)
{
    napi_value result = nullptr;
    NAPI_CALL(env, napi_create_int32(env, value, &result));
    return result;
}

napi_value CreateBoolValue(napi_env env, bool value)
{
    napi_value result = nullptr;
    NAPI_CALL(env, napi_get_boolean(env, value, &result));
    return result;
}

napi_value CreateStringArrayValue(napi_env env, const std::vector<std::string>& values)
{
    napi_value result = nullptr;
    NAPI_CALL(env, napi_create_array_with_length(env, values.size(), &result));
    for (size_t i = 0; i < values.size(); ++i) {
        napi_value element = nullptr;
        NAPI_CALL(env, napi_create_string_utf8(env, values[i].c_str(), values[i].size(), &element));
        NAPI_CALL(env, napi_set_element(env, result, static_cast<uint32_t>(i), element));
    }
    return result;
}

napi_value CreateInt32ArrayValue(napi_env env, const std::vector<int32_t>& values)
{
    napi_value result = nullptr;
    NAPI_CALL(env, napi_create_array_with_length(env, values.size(), &result));
    for (size_t i = 0; i < values.size(); ++i) {
        napi_value element = CreateInt32Value(env, values[i]);
        NAPI_CALL(env, napi_set_element(env, result, static_cast<uint32_t>(i), element));
    }
    return result;
}

// True for the uppercase letters the column alphabet is built from.
static bool IsUpperLetter(char symbol)
{
    return symbol >= SHEET_CHAR_UPPER_A && symbol <= SHEET_CHAR_UPPER_Z;
}

// True for the decimal digits allowed in a row number.
static bool IsDigitSymbol(char symbol)
{
    return symbol >= SHEET_CHAR_DIGIT_ZERO && symbol <= SHEET_CHAR_DIGIT_NINE;
}

// Decodes a one or two letter column label, "A".."ZZ", into its number 1..702.
bool ParseColumnLabel(const std::string& text, int32_t& col)
{
    if (text.empty() || text.size() > SHEET_LABEL_MAX_LENGTH) {
        return false;
    }

    int32_t number = 0;
    for (size_t i = SHEET_TEXT_START; i < text.size(); ++i) {
        if (!IsUpperLetter(text[i])) {
            return false;
        }
        number = number * SHEET_ALPHABET_SIZE + (text[i] - SHEET_CHAR_UPPER_A + SHEET_INDEX_BASE);
    }
    if (number < SHEET_COL_MIN || number > SHEET_COL_MAX) {
        return false;
    }

    col = number;
    return true;
}

// Decodes the row digits starting at start: one to seven digits in 1..1000000.
static bool ParseRowDigits(const std::string& text, size_t start, int32_t& row)
{
    if (start >= text.size() || text.size() - start > SHEET_ROW_MAX_DIGITS) {
        return false;
    }

    int32_t number = 0;
    for (size_t i = start; i < text.size(); ++i) {
        if (!IsDigitSymbol(text[i])) {
            return false;
        }
        number = number * SHEET_DECIMAL_BASE + (text[i] - SHEET_CHAR_DIGIT_ZERO);
    }
    if (number < SHEET_ROW_MIN || number > SHEET_ROW_MAX) {
        return false;
    }

    row = number;
    return true;
}

// Decodes an A1 notation cell, e.g. "B3" or "ZZ1000000", into 1-based indices.
bool ParseCell(const std::string& text, int32_t& row, int32_t& col)
{
    if (text.empty() || text.size() > SHEET_CELL_MAX_LENGTH) {
        return false;
    }

    size_t labelLength = SHEET_TEXT_START;
    while (labelLength < text.size() && IsUpperLetter(text[labelLength])) {
        ++labelLength;
    }
    if (labelLength < SHEET_LABEL_MIN_LENGTH || labelLength > SHEET_LABEL_MAX_LENGTH) {
        return false;
    }
    if (!ParseColumnLabel(text.substr(SHEET_TEXT_START, labelLength), col)) {
        return false;
    }
    return ParseRowDigits(text, labelLength, row);
}

// Encodes a column number 1..702 back to its label, 1 -> "A", 28 -> "AB", 702 -> "ZZ".
std::string ColumnLabelOf(int32_t col)
{
    if (col <= SHEET_ALPHABET_SIZE) {
        std::string label;
        label += static_cast<char>(SHEET_CHAR_UPPER_A + col - SHEET_INDEX_BASE);
        return label;
    }

    int32_t zeroBased = col - SHEET_INDEX_BASE;
    int32_t secondIndex = zeroBased % SHEET_ALPHABET_SIZE;
    int32_t firstIndex = zeroBased / SHEET_ALPHABET_SIZE - SHEET_INDEX_BASE;
    std::string label;
    label += static_cast<char>(SHEET_CHAR_UPPER_A + firstIndex);
    label += static_cast<char>(SHEET_CHAR_UPPER_A + secondIndex);
    return label;
}

// Encodes 1-based cell indices back to A1 notation, e.g. (3, 2) -> "B3".
std::string CellLabelOf(int32_t row, int32_t col)
{
    return ColumnLabelOf(col) + std::to_string(row);
}

// Decodes "topLeft:bottomRight" with both corners valid and topLeft not after bottomRight.
bool ParseRange(const std::string& text, int32_t& firstRow, int32_t& firstCol, int32_t& secondRow, int32_t& secondCol)
{
    size_t separator = text.find(SHEET_RANGE_SEPARATOR);
    if (separator == std::string::npos) {
        return false;
    }
    if (text.find(SHEET_RANGE_SEPARATOR, separator + SHEET_SINGLE_STEP) != std::string::npos) {
        return false;
    }

    std::string left = text.substr(SHEET_TEXT_START, separator);
    std::string right = text.substr(separator + SHEET_SINGLE_STEP);
    if (!ParseCell(left, firstRow, firstCol) || !ParseCell(right, secondRow, secondCol)) {
        return false;
    }
    return firstRow <= secondRow && firstCol <= secondCol;
}

// Decodes one "[<delta>]" bracket of an R1C1 reference and advances the position past it.
static bool ParseBracketDelta(const std::string& text, size_t& position, int32_t& delta)
{
    if (position >= text.size() || text[position] != SHEET_BRACKET_OPEN) {
        return false;
    }
    ++position;

    bool negative = false;
    if (position < text.size() && text[position] == SHEET_NEGATIVE_SIGN) {
        negative = true;
        ++position;
    }

    size_t digitStart = position;
    int32_t number = 0;
    while (position < text.size() && IsDigitSymbol(text[position])) {
        number = number * SHEET_DECIMAL_BASE + (text[position] - SHEET_CHAR_DIGIT_ZERO);
        ++position;
    }
    if (position == digitStart || position - digitStart > SHEET_BRACKET_MAX_DIGITS) {
        return false;
    }
    if (position >= text.size() || text[position] != SHEET_BRACKET_CLOSE) {
        return false;
    }
    ++position;

    delta = negative ? -number : number;
    return true;
}

// Decodes a full R1C1 reference of the exact shape R[<rowDelta>]C[<colDelta>].
bool ParseR1C1(const std::string& text, int32_t& rowDelta, int32_t& colDelta)
{
    if (text.size() < SHEET_R1C1_MIN_LENGTH) {
        return false;
    }
    if (text[SHEET_TEXT_START] != SHEET_R1C1_ROW_PREFIX) {
        return false;
    }

    size_t position = SHEET_R1C1_PREFIX_LENGTH;
    if (!ParseBracketDelta(text, position, rowDelta)) {
        return false;
    }
    if (position >= text.size() || text[position] != SHEET_R1C1_COL_PREFIX) {
        return false;
    }
    ++position;
    if (!ParseBracketDelta(text, position, colDelta)) {
        return false;
    }
    return position == text.size();
}

// Encodes range corners back to "topLeft:bottomRight" notation.
std::string RangeLabelOf(int32_t firstRow, int32_t firstCol, int32_t secondRow, int32_t secondCol)
{
    std::string label = CellLabelOf(firstRow, firstCol);
    label += SHEET_RANGE_SEPARATOR;
    label += CellLabelOf(secondRow, secondCol);
    return label;
}

bool IsValidSheetRow(int32_t row)
{
    return row >= SHEET_ROW_MIN && row <= SHEET_ROW_MAX;
}

bool IsValidSheetColumn(int32_t col)
{
    return col >= SHEET_COL_MIN && col <= SHEET_COL_MAX;
}

// Absolute difference of two values without relying on library helpers.
static int32_t AbsoluteDelta(int32_t first, int32_t second)
{
    return first > second ? first - second : second - first;
}

// Applies both deltas to a cell and reports whether the result stays inside the sheet.
static bool ShiftCellInBounds(int32_t row, int32_t col, int32_t rowDelta, int32_t colDelta,
                              int32_t& newRow, int32_t& newCol)
{
    newRow = row + rowDelta;
    newCol = col + colDelta;
    return IsValidSheetRow(newRow) && IsValidSheetColumn(newCol);
}

// Reads one argument as an A1 notation cell and throws on anything else.
bool ExtractCellArg(napi_env env, napi_value value, int32_t& row, int32_t& col)
{
    std::string text;
    if (!ExtractStringArg(env, value, text)) {
        return false;
    }
    if (!ParseCell(text, row, col)) {
        napi_throw_error(env, nullptr, "Invalid cell reference: expected a label A..ZZ and a row 1..1000000");
        return false;
    }
    return true;
}

// Reads one argument as a "topLeft:bottomRight" range and throws on anything else.
bool ExtractRangeArg(napi_env env,
                     napi_value value,
                     int32_t& firstRow,
                     int32_t& firstCol,
                     int32_t& secondRow,
                     int32_t& secondCol)
{
    std::string text;
    if (!ExtractStringArg(env, value, text)) {
        return false;
    }
    if (!ParseRange(text, firstRow, firstCol, secondRow, secondCol)) {
        napi_throw_error(env, nullptr, "Invalid range: expected topLeft:bottomRight within sheet bounds");
        return false;
    }
    return true;
}

// Reads two cell arguments in one step, throwing on the first invalid one.
static bool ExtractTwoCells(napi_env env,
                            napi_value firstValue,
                            napi_value secondValue,
                            int32_t& firstRow,
                            int32_t& firstCol,
                            int32_t& secondRow,
                            int32_t& secondCol)
{
    return ExtractCellArg(env, firstValue, firstRow, firstCol) &&
           ExtractCellArg(env, secondValue, secondRow, secondCol);
}

napi_value CellToIndices(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_ONE;
    napi_value argv[REQUIRED_ARGS_ONE] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_ONE, "Requires 1 argument: cell");

    int32_t row = 0;
    int32_t col = 0;
    if (!ExtractCellArg(env, argv[ARG_INDEX_ZERO], row, col)) {
        return nullptr;
    }

    std::vector<int32_t> indices;
    indices.push_back(row);
    indices.push_back(col);
    return CreateInt32ArrayValue(env, indices);
}

napi_value IndicesToCell(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_TWO;
    napi_value argv[REQUIRED_ARGS_TWO] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_TWO, "Requires 2 arguments: row, col");

    int32_t row = 0;
    if (!ExtractInt32Arg(env, argv[ARG_INDEX_ZERO], row)) {
        return nullptr;
    }
    NAPI_ASSERT(env, IsValidSheetRow(row), "Row out of range");

    int32_t col = 0;
    if (!ExtractInt32Arg(env, argv[ARG_INDEX_ONE], col)) {
        return nullptr;
    }
    NAPI_ASSERT(env, IsValidSheetColumn(col), "Column out of range");

    return CreateStringValue(env, CellLabelOf(row, col));
}

napi_value IsValidCell(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_ONE;
    napi_value argv[REQUIRED_ARGS_ONE] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_ONE, "Requires 1 argument: cell");

    std::string text;
    if (!ExtractStringArg(env, argv[ARG_INDEX_ZERO], text)) {
        return nullptr;
    }

    int32_t row = 0;
    int32_t col = 0;
    return CreateBoolValue(env, ParseCell(text, row, col));
}

napi_value RowNumberOf(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_ONE;
    napi_value argv[REQUIRED_ARGS_ONE] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_ONE, "Requires 1 argument: cell");

    int32_t row = 0;
    int32_t col = 0;
    if (!ExtractCellArg(env, argv[ARG_INDEX_ZERO], row, col)) {
        return nullptr;
    }
    return CreateInt32Value(env, row);
}

napi_value ColumnNumberOf(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_ONE;
    napi_value argv[REQUIRED_ARGS_ONE] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_ONE, "Requires 1 argument: cell");

    int32_t row = 0;
    int32_t col = 0;
    if (!ExtractCellArg(env, argv[ARG_INDEX_ZERO], row, col)) {
        return nullptr;
    }
    return CreateInt32Value(env, col);
}

napi_value ColumnLabelToNumber(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_ONE;
    napi_value argv[REQUIRED_ARGS_ONE] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_ONE, "Requires 1 argument: column label");

    std::string labelText;
    if (!ExtractStringArg(env, argv[ARG_INDEX_ZERO], labelText)) {
        return nullptr;
    }

    int32_t col = 0;
    if (!ParseColumnLabel(labelText, col)) {
        napi_throw_error(env, nullptr, "Invalid column label: expected 1 or 2 letters between A and ZZ");
        return nullptr;
    }
    return CreateInt32Value(env, col);
}

napi_value ColumnNumberToLabel(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_ONE;
    napi_value argv[REQUIRED_ARGS_ONE] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_ONE, "Requires 1 argument: column number");

    int32_t col = 0;
    if (!ExtractInt32Arg(env, argv[ARG_INDEX_ZERO], col)) {
        return nullptr;
    }
    NAPI_ASSERT(env, IsValidSheetColumn(col), "Column number out of range");

    return CreateStringValue(env, ColumnLabelOf(col));
}

napi_value ColumnAfter(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_ONE;
    napi_value argv[REQUIRED_ARGS_ONE] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_ONE, "Requires 1 argument: column label");

    std::string labelText;
    if (!ExtractStringArg(env, argv[ARG_INDEX_ZERO], labelText)) {
        return nullptr;
    }

    int32_t col = 0;
    if (!ParseColumnLabel(labelText, col)) {
        napi_throw_error(env, nullptr, "Invalid column label: expected 1 or 2 letters between A and ZZ");
        return nullptr;
    }
    NAPI_ASSERT(env, col < SHEET_COL_MAX, "No next column after the last column");

    return CreateStringValue(env, ColumnLabelOf(col + SHEET_AXIS_STEP));
}

napi_value ColumnBefore(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_ONE;
    napi_value argv[REQUIRED_ARGS_ONE] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_ONE, "Requires 1 argument: column label");

    std::string labelText;
    if (!ExtractStringArg(env, argv[ARG_INDEX_ZERO], labelText)) {
        return nullptr;
    }

    int32_t col = 0;
    if (!ParseColumnLabel(labelText, col)) {
        napi_throw_error(env, nullptr, "Invalid column label: expected 1 or 2 letters between A and ZZ");
        return nullptr;
    }
    NAPI_ASSERT(env, col > SHEET_COL_MIN, "No previous column before the first column");

    return CreateStringValue(env, ColumnLabelOf(col - SHEET_AXIS_STEP));
}

napi_value IsValidColumnLabel(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_ONE;
    napi_value argv[REQUIRED_ARGS_ONE] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_ONE, "Requires 1 argument: column label");

    std::string labelText;
    if (!ExtractStringArg(env, argv[ARG_INDEX_ZERO], labelText)) {
        return nullptr;
    }

    int32_t col = 0;
    return CreateBoolValue(env, ParseColumnLabel(labelText, col));
}

napi_value OffsetCell(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_THREE;
    napi_value argv[REQUIRED_ARGS_THREE] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_THREE, "Requires 3 arguments: cell, rowDelta, colDelta");

    int32_t row = 0;
    int32_t col = 0;
    if (!ExtractCellArg(env, argv[ARG_INDEX_ZERO], row, col)) {
        return nullptr;
    }

    int32_t rowDelta = 0;
    if (!ExtractInt32Arg(env, argv[ARG_INDEX_ONE], rowDelta)) {
        return nullptr;
    }
    NAPI_ASSERT(env, rowDelta >= SHEET_MIN_DELTA && rowDelta <= SHEET_MAX_DELTA, "Row delta out of range");

    int32_t colDelta = 0;
    if (!ExtractInt32Arg(env, argv[ARG_INDEX_TWO], colDelta)) {
        return nullptr;
    }
    NAPI_ASSERT(env, colDelta >= SHEET_MIN_DELTA && colDelta <= SHEET_MAX_DELTA, "Column delta out of range");

    int32_t newRow = 0;
    int32_t newCol = 0;
    NAPI_ASSERT(env, ShiftCellInBounds(row, col, rowDelta, colDelta, newRow, newCol),
                "Offset cell leaves the sheet bounds");
    return CreateStringValue(env, CellLabelOf(newRow, newCol));
}

napi_value CellAbove(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_ONE;
    napi_value argv[REQUIRED_ARGS_ONE] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_ONE, "Requires 1 argument: cell");

    int32_t row = 0;
    int32_t col = 0;
    if (!ExtractCellArg(env, argv[ARG_INDEX_ZERO], row, col)) {
        return nullptr;
    }
    NAPI_ASSERT(env, row > SHEET_ROW_MIN, "No cell above the first row");

    return CreateStringValue(env, CellLabelOf(row - SHEET_AXIS_STEP, col));
}

napi_value CellBelow(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_ONE;
    napi_value argv[REQUIRED_ARGS_ONE] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_ONE, "Requires 1 argument: cell");

    int32_t row = 0;
    int32_t col = 0;
    if (!ExtractCellArg(env, argv[ARG_INDEX_ZERO], row, col)) {
        return nullptr;
    }
    NAPI_ASSERT(env, row < SHEET_ROW_MAX, "No cell below the last row");

    return CreateStringValue(env, CellLabelOf(row + SHEET_AXIS_STEP, col));
}

napi_value CellCompare(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_TWO;
    napi_value argv[REQUIRED_ARGS_TWO] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_TWO, "Requires 2 arguments: cell, cell");

    int32_t firstRow = 0;
    int32_t firstCol = 0;
    int32_t secondRow = 0;
    int32_t secondCol = 0;
    if (!ExtractTwoCells(env, argv[ARG_INDEX_ZERO], argv[ARG_INDEX_ONE], firstRow, firstCol, secondRow, secondCol)) {
        return nullptr;
    }

    int32_t order = SHEET_COMPARE_EQUAL;
    if (firstRow != secondRow) {
        order = firstRow < secondRow ? SHEET_COMPARE_BEFORE : SHEET_COMPARE_AFTER;
    } else if (firstCol != secondCol) {
        order = firstCol < secondCol ? SHEET_COMPARE_BEFORE : SHEET_COMPARE_AFTER;
    }
    return CreateInt32Value(env, order);
}

napi_value CellEquals(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_TWO;
    napi_value argv[REQUIRED_ARGS_TWO] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_TWO, "Requires 2 arguments: cell, cell");

    int32_t firstRow = 0;
    int32_t firstCol = 0;
    int32_t secondRow = 0;
    int32_t secondCol = 0;
    if (!ExtractTwoCells(env, argv[ARG_INDEX_ZERO], argv[ARG_INDEX_ONE], firstRow, firstCol, secondRow, secondCol)) {
        return nullptr;
    }

    return CreateBoolValue(env, firstRow == secondRow && firstCol == secondCol);
}

napi_value IsSameRow(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_TWO;
    napi_value argv[REQUIRED_ARGS_TWO] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_TWO, "Requires 2 arguments: cell, cell");

    int32_t firstRow = 0;
    int32_t firstCol = 0;
    int32_t secondRow = 0;
    int32_t secondCol = 0;
    if (!ExtractTwoCells(env, argv[ARG_INDEX_ZERO], argv[ARG_INDEX_ONE], firstRow, firstCol, secondRow, secondCol)) {
        return nullptr;
    }

    return CreateBoolValue(env, firstRow == secondRow);
}

napi_value IsSameColumn(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_TWO;
    napi_value argv[REQUIRED_ARGS_TWO] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_TWO, "Requires 2 arguments: cell, cell");

    int32_t firstRow = 0;
    int32_t firstCol = 0;
    int32_t secondRow = 0;
    int32_t secondCol = 0;
    if (!ExtractTwoCells(env, argv[ARG_INDEX_ZERO], argv[ARG_INDEX_ONE], firstRow, firstCol, secondRow, secondCol)) {
        return nullptr;
    }

    return CreateBoolValue(env, firstCol == secondCol);
}

napi_value CellManhattanDistance(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_TWO;
    napi_value argv[REQUIRED_ARGS_TWO] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_TWO, "Requires 2 arguments: cell, cell");

    int32_t firstRow = 0;
    int32_t firstCol = 0;
    int32_t secondRow = 0;
    int32_t secondCol = 0;
    if (!ExtractTwoCells(env, argv[ARG_INDEX_ZERO], argv[ARG_INDEX_ONE], firstRow, firstCol, secondRow, secondCol)) {
        return nullptr;
    }

    int32_t rowDelta = AbsoluteDelta(firstRow, secondRow);
    int32_t colDelta = AbsoluteDelta(firstCol, secondCol);
    return CreateInt32Value(env, rowDelta + colDelta);
}

napi_value CellChebyshevDistance(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_TWO;
    napi_value argv[REQUIRED_ARGS_TWO] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_TWO, "Requires 2 arguments: cell, cell");

    int32_t firstRow = 0;
    int32_t firstCol = 0;
    int32_t secondRow = 0;
    int32_t secondCol = 0;
    if (!ExtractTwoCells(env, argv[ARG_INDEX_ZERO], argv[ARG_INDEX_ONE], firstRow, firstCol, secondRow, secondCol)) {
        return nullptr;
    }

    int32_t rowDelta = AbsoluteDelta(firstRow, secondRow);
    int32_t colDelta = AbsoluteDelta(firstCol, secondCol);
    return CreateInt32Value(env, rowDelta > colDelta ? rowDelta : colDelta);
}

napi_value CellsAligned(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_TWO;
    napi_value argv[REQUIRED_ARGS_TWO] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_TWO, "Requires 2 arguments: cell, cell");

    int32_t firstRow = 0;
    int32_t firstCol = 0;
    int32_t secondRow = 0;
    int32_t secondCol = 0;
    if (!ExtractTwoCells(env, argv[ARG_INDEX_ZERO], argv[ARG_INDEX_ONE], firstRow, firstCol, secondRow, secondCol)) {
        return nullptr;
    }

    int32_t rowDelta = AbsoluteDelta(firstRow, secondRow);
    int32_t colDelta = AbsoluteDelta(firstCol, secondCol);
    bool aligned = rowDelta == SHEET_ZERO_DELTA || colDelta == SHEET_ZERO_DELTA || rowDelta == colDelta;
    return CreateBoolValue(env, aligned);
}

napi_value RangeIndices(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_ONE;
    napi_value argv[REQUIRED_ARGS_ONE] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_ONE, "Requires 1 argument: range");

    int32_t firstRow = 0;
    int32_t firstCol = 0;
    int32_t secondRow = 0;
    int32_t secondCol = 0;
    if (!ExtractRangeArg(env, argv[ARG_INDEX_ZERO], firstRow, firstCol, secondRow, secondCol)) {
        return nullptr;
    }

    std::vector<int32_t> indices;
    indices.push_back(firstRow);
    indices.push_back(firstCol);
    indices.push_back(secondRow);
    indices.push_back(secondCol);
    return CreateInt32ArrayValue(env, indices);
}

napi_value RangeToString(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_FOUR;
    napi_value argv[REQUIRED_ARGS_FOUR] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_FOUR, "Requires 4 arguments: firstRow, firstCol, secondRow, secondCol");

    int32_t firstRow = 0;
    if (!ExtractInt32Arg(env, argv[ARG_INDEX_ZERO], firstRow)) {
        return nullptr;
    }
    NAPI_ASSERT(env, IsValidSheetRow(firstRow), "First row out of range");

    int32_t firstCol = 0;
    if (!ExtractInt32Arg(env, argv[ARG_INDEX_ONE], firstCol)) {
        return nullptr;
    }
    NAPI_ASSERT(env, IsValidSheetColumn(firstCol), "First column out of range");

    int32_t secondRow = 0;
    if (!ExtractInt32Arg(env, argv[ARG_INDEX_TWO], secondRow)) {
        return nullptr;
    }
    NAPI_ASSERT(env, IsValidSheetRow(secondRow), "Second row out of range");

    int32_t secondCol = 0;
    if (!ExtractInt32Arg(env, argv[ARG_INDEX_THREE], secondCol)) {
        return nullptr;
    }
    NAPI_ASSERT(env, IsValidSheetColumn(secondCol), "Second column out of range");

    NAPI_ASSERT(env, firstRow <= secondRow && firstCol <= secondCol, "topLeft must not come after bottomRight");
    return CreateStringValue(env, RangeLabelOf(firstRow, firstCol, secondRow, secondCol));
}

napi_value IsValidRange(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_ONE;
    napi_value argv[REQUIRED_ARGS_ONE] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_ONE, "Requires 1 argument: range");

    std::string text;
    if (!ExtractStringArg(env, argv[ARG_INDEX_ZERO], text)) {
        return nullptr;
    }

    int32_t firstRow = 0;
    int32_t firstCol = 0;
    int32_t secondRow = 0;
    int32_t secondCol = 0;
    return CreateBoolValue(env, ParseRange(text, firstRow, firstCol, secondRow, secondCol));
}

EXTERN_C_START
static napi_value Init(napi_env env, napi_value exports)
{
    napi_property_descriptor desc[] = {
        DECLARE_NAPI_FUNCTION("cellToIndices", CellToIndices),
        DECLARE_NAPI_FUNCTION("indicesToCell", IndicesToCell),
        DECLARE_NAPI_FUNCTION("isValidCell", IsValidCell),
        DECLARE_NAPI_FUNCTION("rowNumberOf", RowNumberOf),
        DECLARE_NAPI_FUNCTION("columnNumberOf", ColumnNumberOf),
        DECLARE_NAPI_FUNCTION("columnLabelToNumber", ColumnLabelToNumber),
        DECLARE_NAPI_FUNCTION("columnNumberToLabel", ColumnNumberToLabel),
        DECLARE_NAPI_FUNCTION("columnAfter", ColumnAfter),
        DECLARE_NAPI_FUNCTION("columnBefore", ColumnBefore),
        DECLARE_NAPI_FUNCTION("isValidColumnLabel", IsValidColumnLabel),
        DECLARE_NAPI_FUNCTION("offsetCell", OffsetCell),
        DECLARE_NAPI_FUNCTION("cellAbove", CellAbove),
        DECLARE_NAPI_FUNCTION("cellBelow", CellBelow),
        DECLARE_NAPI_FUNCTION("cellCompare", CellCompare),
        DECLARE_NAPI_FUNCTION("cellEquals", CellEquals),
        DECLARE_NAPI_FUNCTION("isSameRow", IsSameRow),
        DECLARE_NAPI_FUNCTION("isSameColumn", IsSameColumn),
        DECLARE_NAPI_FUNCTION("cellManhattanDistance", CellManhattanDistance),
        DECLARE_NAPI_FUNCTION("cellChebyshevDistance", CellChebyshevDistance),
        DECLARE_NAPI_FUNCTION("cellsAligned", CellsAligned),
        DECLARE_NAPI_FUNCTION("rangeIndices", RangeIndices),
        DECLARE_NAPI_FUNCTION("rangeToString", RangeToString),
        DECLARE_NAPI_FUNCTION("isValidRange", IsValidRange),
    };
    NAPI_CALL(env, napi_define_properties(env, exports, sizeof(desc) / sizeof(desc[0]), desc));
    NAPI_CALL_BASE(env, RegisterSpreadsheetOpsFunctions(env, exports), nullptr);
    return exports;
}
EXTERN_C_END

static napi_module spreadsheetSuiteModule = {
    .nm_version = SHEET_MODULE_VERSION,
    .nm_flags = 0,
    .nm_filename = nullptr,
    .nm_register_func = Init,
    .nm_modname = "spreadsheetSuite",
    .nm_priv = ((void*)0),
    .reserved = { 0 },
};

extern "C" __attribute__((constructor)) void SpreadsheetSuiteRegisterModule(void)
{
    napi_module_register(&spreadsheetSuiteModule);
}
