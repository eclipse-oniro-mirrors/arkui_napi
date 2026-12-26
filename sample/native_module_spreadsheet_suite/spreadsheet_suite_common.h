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

#ifndef SAMPLE_NATIVE_MODULE_SPREADSHEET_SUITE_COMMON_H
#define SAMPLE_NATIVE_MODULE_SPREADSHEET_SUITE_COMMON_H

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "napi/native_api.h"

constexpr int REQUIRED_ARGS_ONE = 1;
constexpr int REQUIRED_ARGS_TWO = 2;
constexpr int REQUIRED_ARGS_THREE = 3;
constexpr int REQUIRED_ARGS_FOUR = 4;
constexpr int ARG_INDEX_ZERO = 0;
constexpr int ARG_INDEX_ONE = 1;
constexpr int ARG_INDEX_TWO = 2;
constexpr int ARG_INDEX_THREE = 3;

// Sheet geometry: column labels A..ZZ map to numbers 1..702 and rows run 1..1000000.
constexpr int SHEET_COL_MIN = 1;
constexpr int SHEET_COL_MAX = 702;
constexpr int SHEET_ROW_MIN = 1;
constexpr int SHEET_ROW_MAX = 1000000;
constexpr int SHEET_ALPHABET_SIZE = 26;
constexpr int SHEET_DECIMAL_BASE = 10;
constexpr int SHEET_INDEX_BASE = 1;
constexpr int SHEET_AXIS_STEP = 1;

// Text length limits of the accepted notations.
constexpr size_t SHEET_LABEL_MIN_LENGTH = 1;
constexpr size_t SHEET_LABEL_MAX_LENGTH = 2;
constexpr size_t SHEET_CELL_MAX_LENGTH = 9;
constexpr size_t SHEET_ROW_MAX_DIGITS = 7;
constexpr size_t SHEET_INPUT_MAX_LENGTH = 32;
constexpr size_t SHEET_STRING_NUL_SIZE = 1;
constexpr size_t SHEET_TEXT_START = 0;
constexpr size_t SHEET_SINGLE_STEP = 1;

// Notation characters of cells, ranges and R1C1 references.
constexpr char SHEET_CHAR_UPPER_A = 'A';
constexpr char SHEET_CHAR_UPPER_Z = 'Z';
constexpr char SHEET_CHAR_DIGIT_ZERO = '0';
constexpr char SHEET_CHAR_DIGIT_NINE = '9';
constexpr char SHEET_RANGE_SEPARATOR = ':';
constexpr char SHEET_R1C1_ROW_PREFIX = 'R';
constexpr char SHEET_R1C1_COL_PREFIX = 'C';
constexpr char SHEET_BRACKET_OPEN = '[';
constexpr char SHEET_BRACKET_CLOSE = ']';
constexpr char SHEET_NEGATIVE_SIGN = '-';

// Caps and accepted ranges.
constexpr int SHEET_MAX_CELLS = 1024;
constexpr int SHEET_MAX_LIST_LENGTH = 1024;
constexpr int SHEET_MAX_TOTAL_CELLS = 1000000;
constexpr size_t SHEET_BRACKET_MAX_DIGITS = 8;
constexpr size_t SHEET_R1C1_MIN_LENGTH = 6;
constexpr size_t SHEET_R1C1_PREFIX_LENGTH = 1;
constexpr int SHEET_MIN_INT_ARG = -1000000;
constexpr int SHEET_MAX_INT_ARG = 1000000;
constexpr int SHEET_MIN_DELTA = -1000000;
constexpr int SHEET_MAX_DELTA = 1000000;
constexpr int SHEET_ZERO_DELTA = 0;
constexpr uint32_t SHEET_UINT32_INDEX_ZERO = 0;

// Row-major comparison outcomes of two cells.
constexpr int SHEET_COMPARE_BEFORE = -1;
constexpr int SHEET_COMPARE_EQUAL = 0;
constexpr int SHEET_COMPARE_AFTER = 1;

constexpr int SHEET_MODULE_VERSION = 1;

bool ExtractStringArg(napi_env env, napi_value value, std::string& result);
bool ExtractInt32Arg(napi_env env, napi_value value, int32_t& result);
bool ExtractInt32ArrayArg(napi_env env, napi_value value, std::vector<int32_t>& result);
napi_value CreateStringValue(napi_env env, const std::string& text);
napi_value CreateInt32Value(napi_env env, int32_t value);
napi_value CreateBoolValue(napi_env env, bool value);
napi_value CreateStringArrayValue(napi_env env, const std::vector<std::string>& values);
napi_value CreateInt32ArrayValue(napi_env env, const std::vector<int32_t>& values);

bool ParseColumnLabel(const std::string& text, int32_t& col);
std::string ColumnLabelOf(int32_t col);
bool ParseCell(const std::string& text, int32_t& row, int32_t& col);
std::string CellLabelOf(int32_t row, int32_t col);
bool ParseRange(const std::string& text, int32_t& firstRow, int32_t& firstCol, int32_t& secondRow, int32_t& secondCol);
bool ParseR1C1(const std::string& text, int32_t& rowDelta, int32_t& colDelta);
std::string RangeLabelOf(int32_t firstRow, int32_t firstCol, int32_t secondRow, int32_t secondCol);
bool IsValidSheetRow(int32_t row);
bool IsValidSheetColumn(int32_t col);
bool ExtractCellArg(napi_env env, napi_value value, int32_t& row, int32_t& col);
bool ExtractRangeArg(napi_env env,
                     napi_value value,
                     int32_t& firstRow,
                     int32_t& firstCol,
                     int32_t& secondRow,
                     int32_t& secondCol);

napi_value CellToIndices(napi_env env, napi_callback_info info);
napi_value IndicesToCell(napi_env env, napi_callback_info info);
napi_value IsValidCell(napi_env env, napi_callback_info info);
napi_value RowNumberOf(napi_env env, napi_callback_info info);
napi_value ColumnNumberOf(napi_env env, napi_callback_info info);
napi_value ColumnLabelToNumber(napi_env env, napi_callback_info info);
napi_value ColumnNumberToLabel(napi_env env, napi_callback_info info);
napi_value ColumnAfter(napi_env env, napi_callback_info info);
napi_value ColumnBefore(napi_env env, napi_callback_info info);
napi_value IsValidColumnLabel(napi_env env, napi_callback_info info);
napi_value OffsetCell(napi_env env, napi_callback_info info);
napi_value CellAbove(napi_env env, napi_callback_info info);
napi_value CellBelow(napi_env env, napi_callback_info info);
napi_value CellCompare(napi_env env, napi_callback_info info);
napi_value CellEquals(napi_env env, napi_callback_info info);
napi_value IsSameRow(napi_env env, napi_callback_info info);
napi_value IsSameColumn(napi_env env, napi_callback_info info);
napi_value CellManhattanDistance(napi_env env, napi_callback_info info);
napi_value CellChebyshevDistance(napi_env env, napi_callback_info info);
napi_value CellsAligned(napi_env env, napi_callback_info info);
napi_value RangeIndices(napi_env env, napi_callback_info info);
napi_value RangeToString(napi_env env, napi_callback_info info);
napi_value IsValidRange(napi_env env, napi_callback_info info);

napi_value RangeWidth(napi_env env, napi_callback_info info);
napi_value RangeHeight(napi_env env, napi_callback_info info);
napi_value RangeCellCount(napi_env env, napi_callback_info info);
napi_value RangeContainsCell(napi_env env, napi_callback_info info);
napi_value RangeIntersects(napi_env env, napi_callback_info info);
napi_value RangeIntersection(napi_env env, napi_callback_info info);
napi_value ShiftRange(napi_env env, napi_callback_info info);
napi_value ExpandRange(napi_env env, napi_callback_info info);
napi_value ExpandRangeColumnMajor(napi_env env, napi_callback_info info);
napi_value RangeFirstCell(napi_env env, napi_callback_info info);
napi_value RangeLastCell(napi_env env, napi_callback_info info);
napi_value CornersOfRange(napi_env env, napi_callback_info info);
napi_value ToR1C1(napi_env env, napi_callback_info info);
napi_value FromR1C1(napi_env env, napi_callback_info info);
napi_value IsR1C1Reference(napi_env env, napi_callback_info info);
napi_value SortCells(napi_env env, napi_callback_info info);
napi_value CellsInColumn(napi_env env, napi_callback_info info);
napi_value CellsInRow(napi_env env, napi_callback_info info);
napi_value BoundingRangeOfCells(napi_env env, napi_callback_info info);
napi_value RangeOfRow(napi_env env, napi_callback_info info);
napi_value RangeOfColumn(napi_env env, napi_callback_info info);
napi_value DuplicateCellCheck(napi_env env, napi_callback_info info);
napi_value UniqueCells(napi_env env, napi_callback_info info);

napi_status RegisterSpreadsheetOpsFunctions(napi_env env, napi_value exports);

#endif // SAMPLE_NATIVE_MODULE_SPREADSHEET_SUITE_COMMON_H
