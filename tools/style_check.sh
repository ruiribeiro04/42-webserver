#!/usr/bin/env bash
#
# Mechanical 42-style gate.
#
# The rules implemented here are the ones that can be verified without
# judgement: no namespaces, no using/friend, include guards instead of
# #pragma once, Allman braces, tabs, 80 columns, no debug output, no raw
# new/delete in production code, no trailing whitespace.
#
# Style decisions that need a reviewer (naming, OCF completeness, Tell Don't
# Ask) are documented in docs/style.md and checked by review.

set -u

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT" || exit 1

failures=0
notes=0

ok()   { printf '  ok    %s\n' "$1"; }
fail() { printf '  FAIL  %s\n' "$1"; failures=$((failures + 1)); }
note() { printf '  note  %s\n' "$1"; notes=$((notes + 1)); }

FILES=()
while IFS= read -r file; do
	FILES+=("$file")
done < <(find headers srcs tests -type f \( -name '*.cpp' -o -name '*.hpp' \) | sort)

HEADERS=()
while IFS= read -r file; do
	HEADERS+=("$file")
done < <(find headers tests -type f -name '*.hpp' | sort)

check_absent() {
	local pattern="$1"
	local description="$2"
	shift 2

	local hits
	hits="$(grep -rnE "$pattern" "$@" 2>/dev/null || true)"
	if [ -n "$hits" ]; then
		fail "$description"
		printf '%s\n' "$hits" | sed 's/^/        /'
	else
		ok "$description"
	fi
}

echo "style: scope"

check_absent '\bnamespace\b' "no namespace declarations" "${FILES[@]}"
check_absent '^[[:space:]]*using[[:space:]]' "no using declarations" "${FILES[@]}"
check_absent '\busing[[:space:]]+namespace\b' "no using namespace" "${FILES[@]}"
check_absent '\bfriend\b' "no friend declarations" "${FILES[@]}"

echo "style: headers"

check_absent '#[[:space:]]*pragma[[:space:]]+once' "no #pragma once" "${FILES[@]}"

for file in "${HEADERS[@]}"; do
	guard="$(grep -m1 -E '^#ifndef[[:space:]]+[A-Z0-9_]+_HPP$' "$file" \
		| awk '{print $2}')"
	if [ -z "$guard" ]; then
		fail "missing include guard in $file"
		continue
	fi
	if ! grep -qE "^#[[:space:]]*define[[:space:]]+${guard}$" "$file"; then
		fail "missing '# define ${guard}' in $file"
	fi
	if ! tail -n 3 "$file" | grep -qE '^#endif$'; then
		fail "missing final #endif in $file"
	fi
	if [ "${file#headers/}" != "$file" ]; then
		expected="WEBSERV_$(basename "$file" .hpp | tr '[:lower:]' '[:upper:]')_HPP"
		if [ "$guard" != "$expected" ]; then
			fail "guard $guard does not match $expected in $file"
		fi
	fi
done
if [ "$failures" -eq 0 ]; then
	ok "include guards are present and consistent"
fi

echo "style: formatting"

check_absent '\)[[:space:]]*\{' "opening braces are on their own line" \
	"${FILES[@]}"
check_absent '\b(class|struct)[[:space:]]+[A-Za-z_][A-Za-z0-9_]*[[:space:]]*\{' \
	"class/struct braces are on their own line" "${FILES[@]}"
check_absent '\}[[:space:]]*else' "'else' starts on its own line" "${FILES[@]}"
check_absent '\bdo[[:space:]]*\{' "'do' braces are on their own line" \
	"${FILES[@]}"
check_absent '[[:blank:]]+$' "no trailing whitespace" "${FILES[@]}"
check_absent '^ +' "indentation uses tabs, not leading spaces" "${FILES[@]}"

overlong="$(awk 'length($0) > 80 {
	printf "%s:%d:%d\n", FILENAME, FNR, length($0)
}' "${FILES[@]}")"
if [ -n "$overlong" ]; then
	fail "lines longer than 80 columns"
	printf '%s\n' "$overlong" | sed 's/^/        /'
else
	ok "lines are at most 80 columns"
fi

echo "style: production hygiene"

PRODUCTION=()
while IFS= read -r file; do
	if [ "$file" != "srcs/main.cpp" ] && [ "$file" != "srcs/Logger.cpp" ]; then
		PRODUCTION+=("$file")
	fi
done < <(find srcs -type f -name '*.cpp' | sort)

# main.cpp and Logger.cpp are the only places allowed to write to stderr: the
# first reports a startup failure, the second is the server's single logging
# sink. Neither is debug output.
check_absent '\b(std::cout|std::cerr|std::clog|printf|puts)\b' \
	"no debug output in production code" "${PRODUCTION[@]}"
check_absent '\b(new|delete)\b' "no raw new/delete in production code" srcs

echo
if [ "$failures" -ne 0 ]; then
	printf 'style: %d failure(s), %d note(s)\n' "$failures" "$notes"
	exit 1
fi

printf 'style: ok (%d note(s))\n' "$notes"
