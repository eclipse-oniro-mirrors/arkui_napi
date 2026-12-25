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

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "napi/native_node_api.h"
#include "spreadsheet_suite_common.h"

// Reads a JS array of A1 notation cell references into row/column pairs.
static bool ExtractCellListArg(napi_env env, napi_value value, std::vector<std::pair<int32_t, int32_t>>& result)
{
    bool isArray = false;
    NAPI_CALL_BASE(env, napi_is_array(env, value, &isArray), false);
    if (!isArray) {
        napi_throw_error(env, nullptr, "Argument must be an array of cell references");
        return false;
    }

    uint32_t length = 0;
    NAPI_CALL_BASE(env, napi_get_array_length(env, value, &length), false);
    if (length > static_cast<uint32_t>(SHEET_MAX_LIST_LENGTH)) {
        napi_throw_error(env, nullptr, "Cell list exceeds maximum length");
        return false;
    }

    result.clear();
    result.reserve(length);
    for (uint32_t i = SHEET_UINT32_INDEX_ZERO; i < length; ++i) {
        napi_value element = nullptr;
        NAPI_CALL_BASE(env, napi_get_element(env, value, i, &element), false);
        int32_t row = 0;
        int32_t col = 0;
        if (!ExtractCellArg(env, element, row, col)) {
            return false;
        }
        result.push_back(std::make_pair(row, col));
    }
    return true;
}

// Encodes row/column pairs back to their A1 notation labels.
static std::vector<std::string> CellLabelsOf(const std::vector<std::pair<int32_t, int32_t>>& cells)
{
    std::vector<std::string> labels;
    for (size_t i = 0; i < cells.size(); ++i) {
        labels.push_back(CellLabelOf(cells[i].first, cells[i].second));
    }
    return labels;
}

// Appends one "R[<delta>]" or "C[<delta>]" part; negative deltas print their sign.
static void AppendR1C1Part(std::string& reference, char prefix, int32_t delta)
{
    reference += prefix;
    reference += SHEET_BRACKET_OPEN;
    reference += std::to_string(delta);
    reference += SHEET_BRACKET_CLOSE;
}

// Applies both deltas to all four range corners and reports whether they stay inside the sheet.
static bool ShiftRangeInBounds(int32_t firstRow,
                               int32_t firstCol,
                               int32_t secondRow,
                               int32_t secondCol,
                               int32_t rowDelta,
                               int32_t colDelta)
{
    return IsValidSheetRow(firstRow + rowDelta) && IsValidSheetColumn(firstCol + colDelta) &&
           IsValidSheetRow(secondRow + rowDelta) && IsValidSheetColumn(secondCol + colDelta);
}

napi_value RangeWidth(napi_env env, napi_callback_info info)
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

    return CreateInt32Value(env, secondCol - firstCol + SHEET_INDEX_BASE);
}

napi_value RangeHeight(napi_env env, napi_callback_info info)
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

    return CreateInt32Value(env, secondRow - firstRow + SHEET_INDEX_BASE);
}

napi_value RangeCellCount(napi_env env, napi_callback_info info)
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

    int32_t width = secondCol - firstCol + SHEET_INDEX_BASE;
    int32_t height = secondRow - firstRow + SHEET_INDEX_BASE;
    int32_t count = width * height;
    NAPI_ASSERT(env, count <= SHEET_MAX_TOTAL_CELLS, "Range cell count exceeds the supported maximum");
    return CreateInt32Value(env, count);
}

napi_value RangeContainsCell(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_TWO;
    napi_value argv[REQUIRED_ARGS_TWO] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_TWO, "Requires 2 arguments: range, cell");

    int32_t firstRow = 0;
    int32_t firstCol = 0;
    int32_t secondRow = 0;
    int32_t secondCol = 0;
    if (!ExtractRangeArg(env, argv[ARG_INDEX_ZERO], firstRow, firstCol, secondRow, secondCol)) {
        return nullptr;
    }

    int32_t row = 0;
    int32_t col = 0;
    if (!ExtractCellArg(env, argv[ARG_INDEX_ONE], row, col)) {
        return nullptr;
    }

    bool contains = row >= firstRow && row <= secondRow && col >= firstCol && col <= secondCol;
    return CreateBoolValue(env, contains);
}

napi_value RangeIntersects(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_TWO;
    napi_value argv[REQUIRED_ARGS_TWO] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_TWO, "Requires 2 arguments: range, range");

    int32_t firstRow = 0;
    int32_t firstCol = 0;
    int32_t secondRow = 0;
    int32_t secondCol = 0;
    if (!ExtractRangeArg(env, argv[ARG_INDEX_ZERO], firstRow, firstCol, secondRow, secondCol)) {
        return nullptr;
    }

    int32_t otherFirstRow = 0;
    int32_t otherFirstCol = 0;
    int32_t otherSecondRow = 0;
    int32_t otherSecondCol = 0;
    if (!ExtractRangeArg(env, argv[ARG_INDEX_ONE], otherFirstRow, otherFirstCol, otherSecondRow, otherSecondCol)) {
        return nullptr;
    }

    bool overlaps = firstRow <= otherSecondRow && otherFirstRow <= secondRow && firstCol <= otherSecondCol &&
                    otherFirstCol <= secondCol;
    return CreateBoolValue(env, overlaps);
}

napi_value RangeIntersection(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_TWO;
    napi_value argv[REQUIRED_ARGS_TWO] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_TWO, "Requires 2 arguments: range, range");

    int32_t firstRow = 0;
    int32_t firstCol = 0;
    int32_t secondRow = 0;
    int32_t secondCol = 0;
    if (!ExtractRangeArg(env, argv[ARG_INDEX_ZERO], firstRow, firstCol, secondRow, secondCol)) {
        return nullptr;
    }

    int32_t otherFirstRow = 0;
    int32_t otherFirstCol = 0;
    int32_t otherSecondRow = 0;
    int32_t otherSecondCol = 0;
    if (!ExtractRangeArg(env, argv[ARG_INDEX_ONE], otherFirstRow, otherFirstCol, otherSecondRow, otherSecondCol)) {
        return nullptr;
    }

    int32_t topRow = std::max(firstRow, otherFirstRow);
    int32_t bottomRow = std::min(secondRow, otherSecondRow);
    int32_t leftCol = std::max(firstCol, otherFirstCol);
    int32_t rightCol = std::min(secondCol, otherSecondCol);
    NAPI_ASSERT(env, topRow <= bottomRow && leftCol <= rightCol, "Ranges do not intersect");
    return CreateStringValue(env, RangeLabelOf(topRow, leftCol, bottomRow, rightCol));
}

napi_value ShiftRange(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_THREE;
    napi_value argv[REQUIRED_ARGS_THREE] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_THREE, "Requires 3 arguments: range, rowDelta, colDelta");

    int32_t firstRow = 0;
    int32_t firstCol = 0;
    int32_t secondRow = 0;
    int32_t secondCol = 0;
    if (!ExtractRangeArg(env, argv[ARG_INDEX_ZERO], firstRow, firstCol, secondRow, secondCol)) {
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

    NAPI_ASSERT(env, ShiftRangeInBounds(firstRow, firstCol, secondRow, secondCol, rowDelta, colDelta),
                "Shifted range leaves the sheet bounds");
    return CreateStringValue(env, RangeLabelOf(firstRow + rowDelta, firstCol + colDelta, secondRow + rowDelta,
                                               secondCol + colDelta));
}

napi_value ExpandRange(napi_env env, napi_callback_info info)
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

    int32_t width = secondCol - firstCol + SHEET_INDEX_BASE;
    int32_t height = secondRow - firstRow + SHEET_INDEX_BASE;
    NAPI_ASSERT(env, width * height <= SHEET_MAX_CELLS, "Range expansion exceeds the maximum cell count");

    std::vector<std::string> cells;
    for (int32_t row = firstRow; row <= secondRow; ++row) {
        for (int32_t col = firstCol; col <= secondCol; ++col) {
            cells.push_back(CellLabelOf(row, col));
        }
    }
    return CreateStringArrayValue(env, cells);
}

napi_value ExpandRangeColumnMajor(napi_env env, napi_callback_info info)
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

    int32_t width = secondCol - firstCol + SHEET_INDEX_BASE;
    int32_t height = secondRow - firstRow + SHEET_INDEX_BASE;
    NAPI_ASSERT(env, width * height <= SHEET_MAX_CELLS, "Range expansion exceeds the maximum cell count");

    std::vector<std::string> cells;
    for (int32_t col = firstCol; col <= secondCol; ++col) {
        for (int32_t row = firstRow; row <= secondRow; ++row) {
            cells.push_back(CellLabelOf(row, col));
        }
    }
    return CreateStringArrayValue(env, cells);
}

napi_value RangeFirstCell(napi_env env, napi_callback_info info)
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

    return CreateStringValue(env, CellLabelOf(firstRow, firstCol));
}

napi_value RangeLastCell(napi_env env, napi_callback_info info)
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

    return CreateStringValue(env, CellLabelOf(secondRow, secondCol));
}

napi_value CornersOfRange(napi_env env, napi_callback_info info)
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

    std::vector<std::string> corners;
    corners.push_back(CellLabelOf(firstRow, firstCol));
    corners.push_back(CellLabelOf(firstRow, secondCol));
    corners.push_back(CellLabelOf(secondRow, firstCol));
    corners.push_back(CellLabelOf(secondRow, secondCol));
    return CreateStringArrayValue(env, corners);
}

napi_value ToR1C1(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_TWO;
    napi_value argv[REQUIRED_ARGS_TWO] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_TWO, "Requires 2 arguments: cell, anchor cell");

    int32_t targetRow = 0;
    int32_t targetCol = 0;
    if (!ExtractCellArg(env, argv[ARG_INDEX_ZERO], targetRow, targetCol)) {
        return nullptr;
    }

    int32_t anchorRow = 0;
    int32_t anchorCol = 0;
    if (!ExtractCellArg(env, argv[ARG_INDEX_ONE], anchorRow, anchorCol)) {
        return nullptr;
    }

    std::string reference;
    AppendR1C1Part(reference, SHEET_R1C1_ROW_PREFIX, targetRow - anchorRow);
    AppendR1C1Part(reference, SHEET_R1C1_COL_PREFIX, targetCol - anchorCol);
    return CreateStringValue(env, reference);
}

napi_value FromR1C1(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_TWO;
    napi_value argv[REQUIRED_ARGS_TWO] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_TWO, "Requires 2 arguments: reference, anchor cell");

    std::string referenceText;
    if (!ExtractStringArg(env, argv[ARG_INDEX_ZERO], referenceText)) {
        return nullptr;
    }

    int32_t rowDelta = 0;
    int32_t colDelta = 0;
    if (!ParseR1C1(referenceText, rowDelta, colDelta)) {
        napi_throw_error(env, nullptr, "Invalid R1C1 reference: expected R[<rowDelta>]C[<colDelta>]");
        return nullptr;
    }

    int32_t anchorRow = 0;
    int32_t anchorCol = 0;
    if (!ExtractCellArg(env, argv[ARG_INDEX_ONE], anchorRow, anchorCol)) {
        return nullptr;
    }

    int32_t row = anchorRow + rowDelta;
    int32_t col = anchorCol + colDelta;
    NAPI_ASSERT(env, IsValidSheetRow(row) && IsValidSheetColumn(col), "R1C1 reference resolves outside the sheet");
    return CreateStringValue(env, CellLabelOf(row, col));
}

napi_value IsR1C1Reference(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_ONE;
    napi_value argv[REQUIRED_ARGS_ONE] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_ONE, "Requires 1 argument: reference");

    std::string referenceText;
    if (!ExtractStringArg(env, argv[ARG_INDEX_ZERO], referenceText)) {
        return nullptr;
    }

    int32_t rowDelta = 0;
    int32_t colDelta = 0;
    return CreateBoolValue(env, ParseR1C1(referenceText, rowDelta, colDelta));
}

napi_value SortCells(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_ONE;
    napi_value argv[REQUIRED_ARGS_ONE] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_ONE, "Requires 1 argument: cell list");

    std::vector<std::pair<int32_t, int32_t>> cells;
    if (!ExtractCellListArg(env, argv[ARG_INDEX_ZERO], cells)) {
        return nullptr;
    }

    std::sort(cells.begin(), cells.end());
    return CreateStringArrayValue(env, CellLabelsOf(cells));
}

napi_value CellsInColumn(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_TWO;
    napi_value argv[REQUIRED_ARGS_TWO] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_TWO, "Requires 2 arguments: cell list, column label");

    std::vector<std::pair<int32_t, int32_t>> cells;
    if (!ExtractCellListArg(env, argv[ARG_INDEX_ZERO], cells)) {
        return nullptr;
    }

    std::string labelText;
    if (!ExtractStringArg(env, argv[ARG_INDEX_ONE], labelText)) {
        return nullptr;
    }
    int32_t col = 0;
    if (!ParseColumnLabel(labelText, col)) {
        napi_throw_error(env, nullptr, "Invalid column label: expected 1 or 2 letters between A and ZZ");
        return nullptr;
    }

    std::vector<std::pair<int32_t, int32_t>> filtered;
    for (size_t i = 0; i < cells.size(); ++i) {
        if (cells[i].second == col) {
            filtered.push_back(cells[i]);
        }
    }
    return CreateStringArrayValue(env, CellLabelsOf(filtered));
}

napi_value CellsInRow(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_TWO;
    napi_value argv[REQUIRED_ARGS_TWO] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_TWO, "Requires 2 arguments: cell list, row");

    std::vector<std::pair<int32_t, int32_t>> cells;
    if (!ExtractCellListArg(env, argv[ARG_INDEX_ZERO], cells)) {
        return nullptr;
    }

    int32_t row = 0;
    if (!ExtractInt32Arg(env, argv[ARG_INDEX_ONE], row)) {
        return nullptr;
    }
    NAPI_ASSERT(env, IsValidSheetRow(row), "Row out of range");

    std::vector<std::pair<int32_t, int32_t>> filtered;
    for (size_t i = 0; i < cells.size(); ++i) {
        if (cells[i].first == row) {
            filtered.push_back(cells[i]);
        }
    }
    return CreateStringArrayValue(env, CellLabelsOf(filtered));
}

napi_value BoundingRangeOfCells(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_ONE;
    napi_value argv[REQUIRED_ARGS_ONE] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_ONE, "Requires 1 argument: cell list");

    std::vector<std::pair<int32_t, int32_t>> cells;
    if (!ExtractCellListArg(env, argv[ARG_INDEX_ZERO], cells)) {
        return nullptr;
    }
    NAPI_ASSERT(env, !cells.empty(), "Cell list must not be empty");

    int32_t minRow = cells.front().first;
    int32_t maxRow = cells.front().first;
    int32_t minCol = cells.front().second;
    int32_t maxCol = cells.front().second;
    for (size_t i = 0; i < cells.size(); ++i) {
        minRow = std::min(minRow, cells[i].first);
        maxRow = std::max(maxRow, cells[i].first);
        minCol = std::min(minCol, cells[i].second);
        maxCol = std::max(maxCol, cells[i].second);
    }
    return CreateStringValue(env, RangeLabelOf(minRow, minCol, maxRow, maxCol));
}

napi_value RangeOfRow(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_ONE;
    napi_value argv[REQUIRED_ARGS_ONE] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_ONE, "Requires 1 argument: row");

    int32_t row = 0;
    if (!ExtractInt32Arg(env, argv[ARG_INDEX_ZERO], row)) {
        return nullptr;
    }
    NAPI_ASSERT(env, IsValidSheetRow(row), "Row out of range");

    return CreateStringValue(env, RangeLabelOf(row, SHEET_COL_MIN, row, SHEET_COL_MAX));
}

napi_value RangeOfColumn(napi_env env, napi_callback_info info)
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
    return CreateStringValue(env, RangeLabelOf(SHEET_ROW_MIN, col, SHEET_ROW_MAX, col));
}

napi_value DuplicateCellCheck(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_ONE;
    napi_value argv[REQUIRED_ARGS_ONE] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_ONE, "Requires 1 argument: cell list");

    std::vector<std::pair<int32_t, int32_t>> cells;
    if (!ExtractCellListArg(env, argv[ARG_INDEX_ZERO], cells)) {
        return nullptr;
    }

    std::set<std::pair<int32_t, int32_t>> seen;
    for (size_t i = 0; i < cells.size(); ++i) {
        if (!seen.insert(cells[i]).second) {
            return CreateBoolValue(env, true);
        }
    }
    return CreateBoolValue(env, false);
}

napi_value UniqueCells(napi_env env, napi_callback_info info)
{
    size_t argc = REQUIRED_ARGS_ONE;
    napi_value argv[REQUIRED_ARGS_ONE] = { nullptr };
    NAPI_CALL(env, napi_get_cb_info(env, info, &argc, argv, nullptr, nullptr));
    NAPI_ASSERT(env, argc >= REQUIRED_ARGS_ONE, "Requires 1 argument: cell list");

    std::vector<std::pair<int32_t, int32_t>> cells;
    if (!ExtractCellListArg(env, argv[ARG_INDEX_ZERO], cells)) {
        return nullptr;
    }

    std::set<std::pair<int32_t, int32_t>> uniqueCellsSet(cells.begin(), cells.end());
    std::vector<std::pair<int32_t, int32_t>> ordered(uniqueCellsSet.begin(), uniqueCellsSet.end());
    return CreateStringArrayValue(env, CellLabelsOf(ordered));
}

napi_status RegisterSpreadsheetOpsFunctions(napi_env env, napi_value exports)
{
    napi_property_descriptor desc[] = {
        DECLARE_NAPI_FUNCTION("rangeWidth", RangeWidth),
        DECLARE_NAPI_FUNCTION("rangeHeight", RangeHeight),
        DECLARE_NAPI_FUNCTION("rangeCellCount", RangeCellCount),
        DECLARE_NAPI_FUNCTION("rangeContainsCell", RangeContainsCell),
        DECLARE_NAPI_FUNCTION("rangeIntersects", RangeIntersects),
        DECLARE_NAPI_FUNCTION("rangeIntersection", RangeIntersection),
        DECLARE_NAPI_FUNCTION("shiftRange", ShiftRange),
        DECLARE_NAPI_FUNCTION("expandRange", ExpandRange),
        DECLARE_NAPI_FUNCTION("expandRangeColumnMajor", ExpandRangeColumnMajor),
        DECLARE_NAPI_FUNCTION("rangeFirstCell", RangeFirstCell),
        DECLARE_NAPI_FUNCTION("rangeLastCell", RangeLastCell),
        DECLARE_NAPI_FUNCTION("cornersOfRange", CornersOfRange),
        DECLARE_NAPI_FUNCTION("toR1C1", ToR1C1),
        DECLARE_NAPI_FUNCTION("fromR1C1", FromR1C1),
        DECLARE_NAPI_FUNCTION("isR1C1Reference", IsR1C1Reference),
        DECLARE_NAPI_FUNCTION("sortCells", SortCells),
        DECLARE_NAPI_FUNCTION("cellsInColumn", CellsInColumn),
        DECLARE_NAPI_FUNCTION("cellsInRow", CellsInRow),
        DECLARE_NAPI_FUNCTION("boundingRangeOfCells", BoundingRangeOfCells),
        DECLARE_NAPI_FUNCTION("rangeOfRow", RangeOfRow),
        DECLARE_NAPI_FUNCTION("rangeOfColumn", RangeOfColumn),
        DECLARE_NAPI_FUNCTION("duplicateCellCheck", DuplicateCellCheck),
        DECLARE_NAPI_FUNCTION("uniqueCells", UniqueCells),
    };
    return napi_define_properties(env, exports, sizeof(desc) / sizeof(desc[0]), desc);
}
