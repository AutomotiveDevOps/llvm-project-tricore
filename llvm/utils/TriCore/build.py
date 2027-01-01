#!/usr/bin/env python3
# ===----------------------------------------------------------------------===##
#
# Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
# See https://llvm.org/LICENSE.txt for license information.
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#
# ===----------------------------------------------------------------------===##
"""Build LLVM for TriCore with ccache and distcc, or check single files.

  build.py configure [-- CMAKE_ARGUMENT...]
  build.py build [TARGET...]
  build.py lint FILE...
  build.py hosts

`lint` compiles the objects of a source file, one object that includes a header,
or the tables of a .td file. It reports warnings as failures and checks the
format of the lines that differ from HEAD. Use it for each edit, and `build` at
milestones.

`lint` compiles on this computer. `build` also uses the hosts of distcc, from
DISTCC_HOSTS or the configuration of distcc. Each host must first compile a small
C++ file. A host that fails is not used.

Reference: plans/20270101_020043_tricore-llvm-backend.md, "Build".
"""

import argparse
import concurrent.futures
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile

ROOT = os.path.realpath(os.path.join(os.path.dirname(__file__), *[".."] * 3))
TARGETS = "clang lld lldb llc opt llvm-mc llvm-objdump llvm-readobj llvm-objcopy"
TARGETS += " llvm-ar llvm-nm llvm-size llvm-config yaml2obj obj2yaml split-file"
TARGETS += " FileCheck not count clang-format"
# These headers of a new GCC are what an old compiler on a host rejects.
PROBE = "#include <algorithm>\n#include <map>\n#include <string>\nint probe;\n"
DIAGNOSTIC = re.compile(r"(warning|error): ")


def die(message):
    sys.exit(f"build.py: {message}")


def capture(command, **kwargs):
    return subprocess.run(
        command,
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
        text=True,
        errors="replace",
        **kwargs,
    )


def read_cache(build):
    """Return the variables of the CMake cache, or none for a new build tree."""
    try:
        with open(os.path.join(build, "CMakeCache.txt")) as f:
            return dict(re.findall(r"^([^#/\s][^:]*):[^=]*=(.*)$", f.read(), re.M))
    except FileNotFoundError:
        return {}


def is_local(host):
    return re.match(r"(localhost|127\.0\.0\.1)(/|,|$)", host) is not None


def probe_host(host, compiler):
    """Return None if the host compiles C++, else the reason."""
    with tempfile.TemporaryDirectory() as d:
        source = os.path.join(d, "probe.cpp")
        with open(source, "w") as f:
            f.write(PROBE)
        env = dict(os.environ, DISTCC_HOSTS=host, DISTCC_FALLBACK="0", DISTCC_DIR=d)
        command = ["distcc", compiler, "-std=c++17", "-c", source, "-o", source + ".o"]
        try:
            r = capture(command, env=env, timeout=20)
        except subprocess.TimeoutExpired:
            return "no answer in 20 seconds"
    if r.returncode == 0:
        return None
    lines = r.stdout.strip().splitlines() or [f"exit code {r.returncode}"]
    return next((l for l in lines if DIAGNOSTIC.search(l)), lines[0])


def find_hosts(compiler):
    """Return the usable remote hosts and a list of (host, reason) for the others."""
    if not shutil.which("distcc"):
        return [], []
    hosts = capture(["distcc", "--show-hosts"]).stdout.split()
    remote = [h for h in hosts if not is_local(h) and not h.startswith("-")]
    with concurrent.futures.ThreadPoolExecutor(max(1, len(remote))) as pool:
        reasons = dict(zip(remote, pool.map(lambda h: probe_host(h, compiler), remote)))
    bad = [(h, r) for h, r in reasons.items() if r]
    if len(bad) == len(remote):
        return [], bad
    return [h for h in remote if not reasons[h]], bad


def build_environment(cache):
    """Return the environment and the number of jobs for Ninja."""
    env = dict(os.environ)
    launcher = os.path.basename(cache.get("CMAKE_CXX_COMPILER_LAUNCHER", ""))
    hosts = []
    if launcher in ("ccache", "distcc"):
        hosts, bad = find_hosts(cache["CMAKE_CXX_COMPILER"])
        for host, reason in bad:
            print(f"build.py: not using {host}: {reason}", file=sys.stderr)
    if not hosts:
        env.pop("CCACHE_PREFIX", None)
        env["DISTCC_HOSTS"] = "localhost"
        return env, os.cpu_count()
    # This computer preprocesses for all hosts. If it also compiles on each CPU,
    # the other hosts wait, and the build takes about twice as long.
    cpus = os.cpu_count()
    hosts += [f"localhost/{max(1, cpus // 4)}", f"--localslots_cpp={2 * cpus}"]
    env["DISTCC_HOSTS"] = " ".join(hosts)
    if launcher == "ccache":
        env["CCACHE_PREFIX"] = "distcc"
    return env, int(capture(["distcc", "-j"], env=env).stdout)


def configure(build, o):
    cache = read_cache(build)
    args = {
        "CMAKE_BUILD_TYPE": "Release",
        "CMAKE_EXPORT_COMPILE_COMMANDS": "ON",
        # distcc cannot send a file that uses a precompiled header.
        "CMAKE_DISABLE_PRECOMPILE_HEADERS": "ON",
        "LLVM_ENABLE_ASSERTIONS": "ON",
        "LLVM_ENABLE_PROJECTS": "clang;lld;lldb",
        "LLVM_TARGETS_TO_BUILD": "host",
        "LLVM_EXPERIMENTAL_TARGETS_TO_BUILD": "TriCore",
        "CLANG_ENABLE_CIR": "OFF",
        "CLANG_ENABLE_STATIC_ANALYZER": "OFF",
        "LLDB_ENABLE_PYTHON": "ON",
        "LLDB_ENABLE_LUA": "OFF",
        # Ninja gets a job for each slot of each host. These jobs run only here.
        "LLVM_PARALLEL_LINK_JOBS": str(max(1, os.cpu_count() // 2)),
        "LLVM_PARALLEL_TABLEGEN_JOBS": str(os.cpu_count()),
    }
    # Another compiler would make CMake discard the cache of a build tree.
    for language, compiler in ("C", o.cc), ("CXX", o.cxx):
        old = cache.get(f"CMAKE_{language}_COMPILER")
        path = shutil.which(compiler or old or "")
        if not path:
            die(f"no compiler {compiler or old}; use --cc and --cxx")
        if old and os.path.realpath(path) != os.path.realpath(old):
            die(f"{build} uses {old}; use another build folder for {path}")
        if not old:
            args[f"CMAKE_{language}_COMPILER"] = path
    if not cache and "clang" in os.path.basename(args["CMAKE_CXX_COMPILER"]):
        # distcc sends expanded macros, for which clang gives these warnings falsely.
        # Do not use -frewrite-includes against them: ccache then ignores -D, and
        # distcc drops it.
        names = (
            "constant-logical-operand",
            "tautological-compare",
            "parentheses-equality",
        )
        flags = " ".join("-Wno-" + name for name in names)
        args["CMAKE_C_FLAGS"] = args["CMAKE_CXX_FLAGS"] = flags
    launcher = shutil.which("ccache") or shutil.which("distcc")
    if launcher:
        args["CMAKE_C_COMPILER_LAUNCHER"] = launcher
        args["CMAKE_CXX_COMPILER_LAUNCHER"] = launcher
    command = ["cmake", "-G", "Ninja", "-S", os.path.join(ROOT, "llvm"), "-B", build]
    command += [f"-D{k}={v}" for k, v in args.items()] + o.cmake_args
    return subprocess.run(command).returncode


def run_build(build, o):
    env, jobs = build_environment(configured(build))
    command = ["ninja", "-C", build, f"-j{o.jobs or jobs}"]
    return subprocess.run(command + (o.targets or TARGETS.split()), env=env).returncode


def configured(build):
    cache = read_cache(build)
    if not cache or not os.path.exists(os.path.join(build, "build.ninja")):
        die(f"{build} is not configured; run build.py configure first")
    return cache


def objects_of_sources(build):
    """Map each source file to its objects."""
    with open(os.path.join(build, "compile_commands.json")) as f:
        result = {}
        for entry in json.load(f):
            source = os.path.realpath(entry["file"])
            output = os.path.join(build, entry["output"])
            result.setdefault(source, []).append(os.path.relpath(output, build))
        return result


def object_of_header(build, header):
    """Return an object that includes the header, if possible of its own source."""
    stem = os.path.splitext(os.path.basename(header))[0]
    found = current = None
    command = ["ninja", "-C", build, "-t", "deps"]
    with subprocess.Popen(command, stdout=subprocess.PIPE, text=True) as p:
        for line in p.stdout:
            if not line.startswith(" "):
                current = line.split(":")[0]
            elif os.path.basename(line.strip()) == os.path.basename(header):
                path = os.path.join(build, line.strip())
                if os.path.realpath(path) != header:
                    continue
                found = found or current
                if os.path.basename(current).split(".")[0] == stem:
                    found = current
                    break
        p.kill()
    return found


def targets_of_tables(path):
    """Return the TableGen targets of the nearest CMakeLists.txt."""
    d = os.path.dirname(path)
    while d.startswith(ROOT + os.sep):
        try:
            with open(os.path.join(d, "CMakeLists.txt")) as f:
                text = f.read()
        except FileNotFoundError:
            text = ""
        targets = re.findall(r"add_public_tablegen_target\((\w+)\)", text)
        targets += re.findall(r"^\s*TARGET (\w+)", text, re.M)
        if targets:
            return targets
        d = os.path.dirname(d)
    return []


def check_format(build, path):
    """Return the format changes for the lines of the file that differ from HEAD."""
    tool = os.path.join(build, "bin", "clang-format")
    tool = tool if os.path.exists(tool) else shutil.which("clang-format")
    if not tool:
        print("build.py: no clang-format, format not checked", file=sys.stderr)
        return ""
    script = os.path.join(ROOT, "clang/tools/clang-format/git-clang-format")
    command = [sys.executable, script, "--binary", tool, "--diff", "HEAD", "--", path]
    r = capture(command, cwd=ROOT)
    clean = re.match(r"(no modified files|clang-format did not modify)", r.stdout)
    return "" if clean or (r.returncode == 0 and not r.stdout.strip()) else r.stdout


def lint(build, o):
    configured(build)
    sources = objects_of_sources(build)
    work = []
    for name in o.files:
        path = os.path.realpath(name)
        if not os.path.isfile(path):
            die(f"no file {name}")
        extension = os.path.splitext(path)[1]
        if extension == ".td":
            targets = targets_of_tables(path)
        elif extension in (".h", ".def", ".inc"):
            targets = [object_of_header(build, path)]
        else:
            targets = sources.get(path, [])
        if not targets or not targets[0]:
            die(f"nothing in {build} compiles {name}")
        work.append((name, path, targets))
    # Compile here and without old results of ccache. clang gives false warnings for
    # the preprocessed source that distcc sends.
    env = dict(os.environ, CCACHE_RECACHE="1", DISTCC_HOSTS="localhost")
    env.pop("CCACHE_PREFIX", None)
    jobs = os.cpu_count()
    failures = 0
    for name, path, targets in work:
        # Compile again, or the warnings of an earlier build would stay hidden.
        for target in targets:
            if target.endswith(".o"):
                target = os.path.join(build, target)
                if os.path.exists(target):
                    os.remove(target)
        command = ["ninja", "--quiet", "-C", build, "-k0", f"-j{o.jobs or jobs}"]
        r = capture(command + targets, env=env)
        # Ninja prints the long command line after the name of a failed target.
        output = re.sub(r"^FAILED: (.*)\n.*\n", r"FAILED: \1\n", r.stdout, flags=re.M)
        problems = (
            "" if o.no_format or path.endswith(".td") else check_format(build, path)
        )
        bad = r.returncode != 0 or DIAGNOSTIC.search(output) or problems
        failures += bool(bad)
        if bad:
            sys.stdout.write(output + problems)
        print(f"{name}: {'FAILED' if bad else 'ok'} ({' '.join(targets)})", flush=True)
    return failures != 0


def show_hosts(build, o):
    compiler = read_cache(build).get("CMAKE_CXX_COMPILER", o.cxx or "clang++-21")
    hosts, bad = find_hosts(compiler)
    for host in hosts:
        print(f"{host}: ok")
    for host, reason in bad:
        print(f"{host}: {reason}")
    if not hosts:
        print("no usable remote host; everything compiles here")
    return bool(bad)


def main():
    p = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter
    )
    p.add_argument("-B", "--build", default=os.path.join(ROOT, "build", "llvm"))
    p.add_argument("-j", "--jobs", type=int, help="default: the slots of all hosts")
    commands = p.add_subparsers(dest="command", required=True)
    c = commands.add_parser("configure", help="run CMake")
    c.add_argument("--cc", help="C compiler of a new build tree (clang-21)")
    c.add_argument("--cxx", help="C++ compiler of a new build tree (clang++-21)")
    c.add_argument("cmake_args", nargs="*", metavar="CMAKE_ARGUMENT")
    c.set_defaults(run=configure)
    c = commands.add_parser("build", help="build targets")
    c.add_argument("targets", nargs="*", metavar="TARGET", help=f"default: {TARGETS}")
    c.set_defaults(run=run_build)
    c = commands.add_parser("lint", help="compile and check single files")
    c.add_argument("--no-format", action="store_true")
    c.add_argument("files", nargs="+", metavar="FILE")
    c.set_defaults(run=lint)
    c = commands.add_parser("hosts", help="test the distcc hosts")
    c.add_argument("--cxx", help="compiler to test without a build tree")
    c.set_defaults(run=show_hosts)
    o = p.parse_args()
    build = os.path.realpath(o.build)
    if o.command == "configure" and not read_cache(build):
        # Different hosts give the same code with this version.
        o.cc, o.cxx = o.cc or "clang-21", o.cxx or "clang++-21"
    return o.run(build, o)


if __name__ == "__main__":
    sys.exit(main())
