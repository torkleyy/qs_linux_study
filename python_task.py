import copy

# for matrix1
#
# we're using row major
#
# expected is:
#
# m'[0][0] := m[3][0]
# m'[0][1] := m[2][0]
# ...
# m'[1][0] := m[3][1]
# ...
# m'[3][3] := m[0][3]
#
#
# for a square 4x4 matrix, these are the swaps
# 
# swap(00, 03, 33, 30)
# swap(01, 13, 32, 10)
# swap(02, 23, 23, 20)
# swap(03, 33, 30, 00)

def rotate_in_place(matrix, start_row=0, start_col=0, end_row=None, end_col=None):
    # we assume a square matrix
    assert len(matrix) == len(matrix[0])

    if end_row is None:
        end_row = len(matrix)
    if end_col is None:
        end_col = len(matrix)

    size = end_row - start_row
    assert size == (end_col - start_col)

    # already rotated
    if size <= 1:
        return

    last_row = end_row - 1
    last_col = end_col - 1

    # rotate outermost elements, then recurse on the inner square
    for offset in range(size - 1):
        tmp = matrix[start_row][start_col + offset]

        matrix[start_row][start_col + offset] = matrix[last_row - offset][start_col]
        matrix[last_row - offset][start_col] = matrix[last_row][last_col - offset]
        matrix[last_row][last_col - offset] = matrix[start_row + offset][last_col]
        matrix[start_row + offset][last_col] = tmp

    rotate_in_place(matrix, start_row + 1, start_col + 1, end_row - 1, end_col - 1)


def rotate_in_place_dc(matrix):
    orig = copy.deepcopy(matrix)
    n = len(matrix)
    for r in range(n):
        for c in range(n):
            matrix[r][c] = orig[n-c-1][r]


def rotated(matrix):
    n = len(matrix)
    return [[matrix[r][c] for r in reversed(range(n))] for c in range(n)]


MATRIX1 = [
    [ 1,  2,  3,  4],
    [ 5,  6,  7,  8],
    [ 9, 10, 11, 12],
    [13, 14, 15, 16]
]

EXPECTED1 = [
    [13,  9,  5,  1],
    [14, 10,  6,  2],
    [15, 11,  7,  3],
    [16, 12,  8,  4]
]

MATRIX2 = [
    [ 1,  2,  3,  4,  5,  6,  7],
    [ 8,  9, 10, 11, 12, 13, 14],
    [15, 16, 17, 18, 19, 20, 21],
    [22, 23, 24, 25, 26, 27, 28],
    [29, 30, 31, 32, 33, 34, 35],
    [36, 37, 38, 39, 40, 41, 42],
    [43, 44, 45, 46, 47, 48, 49]
]

EXPECTED2 = [
    [43, 36, 29, 22, 15,  8,  1],
    [44, 37, 30, 23, 16,  9,  2],
    [45, 38, 31, 24, 17, 10,  3],
    [46, 39, 32, 25, 18, 11,  4],
    [47, 40, 33, 26, 19, 12,  5],
    [48, 41, 34, 27, 20, 13,  6],
    [49, 42, 35, 28, 21, 14,  7]
]

for testcase, expected in ((MATRIX1, EXPECTED1), (MATRIX2, EXPECTED2)):
    m = rotated(testcase)
    if m != expected:
        print('Testcase failed. Actual vs. Expected:')
        n = len(expected)
        for r1, r2 in zip(m, expected):
            print(f'{str(r1):<{4*n}} {r2}')
        print()
    else:
        print('Testcase OK!')

for testcase, expected in ((MATRIX1, EXPECTED1), (MATRIX2, EXPECTED2)):
    testcase = copy.deepcopy(testcase)
    rotate_in_place(testcase)
    if testcase != expected:
        print('Testcase failed. Actual vs. Expected:')
        n = len(expected)
        for r1, r2 in zip(testcase, expected):
            print(f'{str(r1):<{4*n}} {r2}')
        print()
    else:
        print('Testcase OK!')


for testcase, expected in ((MATRIX1, EXPECTED1), (MATRIX2, EXPECTED2)):
    testcase = copy.deepcopy(testcase)
    rotate_in_place_dc(testcase)
    if testcase != expected:
        print('Testcase failed. Actual vs. Expected:')
        n = len(expected)
        for r1, r2 in zip(testcase, expected):
            print(f'{str(r1):<{4*n}} {r2}')
        print()
    else:
        print('Testcase OK!')
