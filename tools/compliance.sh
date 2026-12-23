#!/usr/bin/env bash
#
# Static compliance gate for the webserv project.
#
# It encodes the subject/eval-sheet rules that can be checked mechanically:
#   - required Makefile targets and C++98 flags;
#   - no forbidden system calls or external libraries;
#   - no C headers where a C++ equivalent exists;
#   - an audit list of errno usages in files that perform socket I/O;
#   - the 42-provided binaries stay out of the repository.
#
# Heuristics are intentionally conservative: anything suspicious is printed as
# a review note, only clear violations fail the gate.

set -u

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT" || exit 1

failures=0
notes=0

ok()   { printf '  ok    %s\n' "$1"; }
fail() { printf '  FAIL  %s\n' "$1"; failures=$((failures + 1)); }
note() { printf '  note  %s\n' "$1"; notes=$((notes + 1)); }

echo "compliance: Makefile"

for target in all clean fclean re; do
	if grep -qE "^${target}:" Makefile; then
		ok "target '${target}'"
	else
		fail "missing target '${target}'"
	fi
done

if grep -qE '^\$\(NAME\):' Makefile; then
	ok 'target $(NAME)'
else
	fail 'missing target $(NAME)'
fi

if grep -q -- '-std=c++98' Makefile; then
	ok 'C++98 standard flag'
else
	fail 'CXXFLAGS does not pin -std=c++98'
fi

for flag in -Wall -Wextra -Werror; do
	if grep -q -- "$flag" Makefile; then
		ok "flag $flag"
	else
		fail "missing flag $flag"
	fi
done

for flag in -Wconversion -Wsign-conversion -Wold-style-cast -Wshadow -Wpedantic; do
	if grep -q -- "$flag" Makefile; then
		ok "strict flag $flag"
	else
		fail "missing strict flag $flag"
	fi
done

echo "compliance: C++98 toolchain"

probe_dir="$(mktemp -d)"
trap 'rm -rf "$probe_dir"' EXIT

cat > "$probe_dir/probe.cpp" <<'EOF'
#include <string>
#include <vector>

class Probe
{
public:
	Probe() : _name("probe") {}
	explicit Probe(const std::string &name) : _name(name) {}
	~Probe() {}
	Probe(const Probe &other) : _name(other._name) {}
	Probe &operator=(const Probe &other)
	{
		if (this != &other)
			_name = other._name;
		return *this;
	}
	const std::string &name() const { return _name; }
private:
	std::string _name;
};

int main()
{
	std::vector<Probe> probes;
	probes.push_back(Probe("webserv"));
	return probes.front().name() == "webserv" ? 0 : 1;
}
EOF

if ${CXX:-c++} -std=c++98 -Wall -Wextra -Werror -pedantic \
	"$probe_dir/probe.cpp" -o "$probe_dir/probe" 2> "$probe_dir/probe.err"; then
	ok "strict C++98 probe compiles"
else
	fail "strict C++98 probe does not compile"
	sed 's/^/        /' "$probe_dir/probe.err"
fi

if [ -x "$probe_dir/probe" ] && "$probe_dir/probe"; then
	ok "strict C++98 probe runs"
else
	fail "strict C++98 probe does not run"
fi

echo "compliance: forbidden constructs"

forbidden='\b(sigaction|accept4|sendfile|mkstemp|SO_REUSEPORT|getnameinfo|sysconf|close_range)\b'
hits="$(grep -rnE "$forbidden" srcs headers 2>/dev/null || true)"
if [ -n "$hits" ]; then
	fail "forbidden system call / flag in srcs/ or headers/"
	printf '%s\n' "$hits" | sed 's/^/        /'
else
	ok "no forbidden system calls"
fi

banned_c='\b(memset|memcpy|memmove|strcpy|strcat|strlen|sprintf|snprintf|atoi|atol|malloc|calloc|realloc|free)[[:space:]]*\('
hits="$(grep -rnE "$banned_c" srcs headers 2>/dev/null || true)"
if [ -n "$hits" ]; then
	fail "forbidden C library function in srcs/ or headers/"
	printf '%s\n' "$hits" | sed 's/^/        /'
else
	ok "no forbidden C library functions"
fi

errno_io='SystemError[[:space:]]*\([[:space:]]*"(read|write|send|recv)"[[:space:]]*,[[:space:]]*errno'
hits="$(grep -rnE "$errno_io" srcs headers 2>/dev/null || true)"
if [ -n "$hits" ]; then
	fail "errno inspected after a readiness-driven read/write"
	printf '%s\n' "$hits" | sed 's/^/        /'
else
	ok "no errno after read/write"
fi

libs="$(grep -rnE '#[[:space:]]*include[[:space:]]*[<"](boost|curl|openssl|zlib)' srcs headers 2>/dev/null || true)"
if [ -n "$libs" ]; then
	fail "external library include in srcs/ or headers/"
	printf '%s\n' "$libs" | sed 's/^/        /'
else
	ok "no external library includes"
fi

echo "compliance: C++ over C headers"

c_headers='#[[:space:]]*include[[:space:]]*<(string|stdio|stdlib|ctype|time|math)\.h>'
c_hits="$(grep -rnE "$c_headers" srcs headers 2>/dev/null || true)"
if [ -n "$c_hits" ]; then
	fail "C header used where a C++ equivalent exists"
	printf '%s\n' "$c_hits" | sed 's/^/        /'
else
	ok "C++ headers preferred"
fi

echo "compliance: errno audit (review list)"

audited=0
while IFS= read -r file; do
	if grep -qE '\b(read|recv|send|write)[[:space:]]*\(' "$file" && grep -q 'errno' "$file"; then
		audited=$((audited + 1))
		note "errno referenced in an I/O file: $file"
		grep -n 'errno' "$file" | sed 's/^/        /'
	fi
done < <(find srcs headers -name '*.cpp' -o -name '*.hpp' 2>/dev/null)

if [ "$audited" -eq 0 ]; then
	ok "no errno in files performing socket I/O"
fi

echo "compliance: repository hygiene"

if git ls-files --error-unmatch tester cgi_tester >/dev/null 2>&1; then
	fail "42-provided binaries are tracked by git"
else
	ok "42-provided binaries are untracked"
fi

sources="$(find srcs headers -name '*.cpp' -o -name '*.hpp' 2>/dev/null | wc -l | tr -d ' ')"
printf '  info  %s source files\n' "$sources"

echo
if [ "$failures" -ne 0 ]; then
	printf 'compliance: %d failure(s), %d note(s)\n' "$failures" "$notes"
	exit 1
fi

printf 'compliance: ok (%d note(s) for manual review)\n' "$notes"
