# SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

"""One configuration and execution path for the Bazel setup commands."""

from __future__ import annotations

import argparse
import os
import re
import shutil
import subprocess
import sys
from collections.abc import Sequence
from pathlib import Path
from typing import Any

ACTIONS = {"config", "build", "test", "coverage", "clean"}


def boolean(value: str) -> bool:
    if value.lower() in ("on", "true", "1", "yes"):
        return True
    if value.lower() in ("off", "false", "0", "no"):
        return False
    raise argparse.ArgumentTypeError("expected on or off")


def argument_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(
        description="Build ParallelCommunicator with Bazel. Named options override "
        "dotted shortcuts.",
        epilog="Examples: build.test.release; config.shared --target "
        "//:ParallelCommunicator; coverage --compiler clang",
        allow_abbrev=False,
    )
    parser.add_argument(
        "--compiler",
        help="default, clang, gcc, msvc, clang-cl, or a versioned compiler/path",
    )
    parser.add_argument(
        "--target", action="append", help="Target pattern; repeat for multiple targets"
    )
    parser.add_argument("--mpi", type=boolean)
    parser.add_argument("--compilation-mode", choices=("fastbuild", "dbg", "opt"))
    parser.add_argument(
        "--test-output", choices=("errors", "all", "summary", "streamed")
    )
    parser.add_argument("--batch", action="store_true")
    parser.add_argument(
        "--output-root",
        help="Bazel output/cache directory, also used for generated convenience links",
    )
    parser.add_argument("--cxx-standard", choices=("20", "23"))
    parser.add_argument("--linkage", choices=("static", "shared"))
    parser.add_argument(
        "--lockfile-mode", choices=("error", "update", "off"), default="error"
    )
    return parser


def parse_arguments(
    arguments: list[str],
) -> tuple[argparse.Namespace, dict[str, Any], set[str]]:
    parser = argument_parser()
    named, remaining = parser.parse_known_args(arguments)
    legacy: dict[str, Any] = dict(
        compiler="default",
        mode="dbg",
        standard="20",
        linkage="static",
        mpi=False,
        test_output="errors",
    )
    actions = set()
    tokens = []
    for argument in remaining:
        # Compiler paths can contain dots, spaces, and case-sensitive components.
        if re.search(r"[/\\]", argument):
            tokens.append(argument)
        else:
            tokens.extend(argument.lower().split("."))
    for token in tokens:
        if token in ACTIONS:
            actions.add(token)
        elif token == "mpi":
            legacy["mpi"] = True
        elif token in ("debug", "release", "relwithdebinfo"):
            legacy["mode"] = {
                "debug": "dbg",
                "release": "opt",
                "relwithdebinfo": "opt",
            }[token]
            legacy["debug_symbols"] = token == "relwithdebinfo"
        elif token in ("cxx20", "cxx23"):
            legacy["standard"] = token[3:]
        elif token in ("shared", "static"):
            legacy["linkage"] = token
        elif token == "vv":
            legacy["test_output"] = "all"
        elif token == "batch":
            named.batch = True
        elif re.fullmatch(
            r"(?:clang(?:-cl)?|gcc|g\+\+)(?:-\d+)?|msvc|default",
            Path(token).name.lower(),
        ):
            legacy["compiler"] = token
        else:
            parser.error(f"unsupported action or option {token!r}; see --help")
    for field, source in [("mode", "compilation_mode"), ("standard", "cxx_standard")]:
        value = getattr(named, source)
        if value is not None:
            legacy[field] = value
    for field in (
        "compiler",
        "linkage",
        "mpi",
        "test_output",
    ):
        value = getattr(named, field)
        if value is not None:
            legacy[field] = value
    if not actions:
        parser.error("specify config, build, test, coverage, or clean")
    return named, legacy, actions


def compiler_pair(compiler: str) -> tuple[str, str] | None:
    if compiler == "default":
        return None
    if compiler == "msvc":
        return "cl", "cl"
    name = Path(compiler).name.lower().removesuffix(".exe")
    if name == "clang-cl":
        return compiler, compiler
    if re.fullmatch(r"clang(?:-\d+)?", name):
        return compiler, str(
            Path(compiler).with_name(Path(compiler).name.replace("clang", "clang++", 1))
        )
    if re.fullmatch(r"(?:gcc|g\+\+)(?:-\d+)?", name):
        if "g++" in name:
            return (
                str(
                    Path(compiler).with_name(
                        Path(compiler).name.replace("g++", "gcc", 1)
                    )
                ),
                compiler,
            )
        return compiler, str(
            Path(compiler).with_name(Path(compiler).name.replace("gcc", "g++", 1))
        )
    raise ValueError(f"Unsupported compiler {compiler!r}")


def valid_lcov(text: str) -> bool:
    return any(line.startswith("SF:") for line in text.splitlines()) and any(
        re.fullmatch(r"DA:\d+,\d+(?:,.*)?", line) for line in text.splitlines()
    )


class BazelBuild:
    """Translate setup options into Bazel commands and run them."""

    def __init__(self, arguments: list[str], root: Path | None = None) -> None:
        self.options, self.settings, self.actions = parse_arguments(arguments)
        self.root = Path(root or Path(__file__).resolve().parents[2]).resolve()
        executable = shutil.which("bazelisk") or shutil.which("bazel")
        if not executable:
            raise RuntimeError("Install bazelisk or bazel")
        self.prefix = [executable]
        if executable.lower().endswith((".cmd", ".bat")):
            self.prefix = ["cmd.exe", "/c", executable]
        if self.options.batch:
            self.prefix.append("--batch")
        self.flags = ["--lockfile_mode=" + self.options.lockfile_mode]
        if self.options.output_root:
            output = Path(self.options.output_root).resolve()
            self.prefix.append("--output_user_root=" + str(output))
            self.flags.append("--symlink_prefix=" + str(output / "links") + "/")
        s = self.settings
        self.flags.extend(["-c", s["mode"]])
        if s.get("debug_symbols"):
            self.flags.append("--copt=" + ("/Zi" if os.name == "nt" else "-g"))
        if "coverage" in self.actions:
            if os.name == "nt":
                raise ValueError(
                    "Coverage collection is supported with Clang/GCC on Linux and macOS"
                )
            if s["compiler"] == "default":
                s["compiler"] = "clang"
        pair = compiler_pair(s["compiler"])
        if pair:
            self.flags.extend(["--repo_env=CC=" + pair[0], "--repo_env=CXX=" + pair[1]])
        standard = ("/std:c++" if os.name == "nt" else "-std=c++") + s["standard"]
        if os.name == "nt" and s["standard"] == "23":
            standard = "/std:c++latest"
        self.flags.extend(["--cxxopt=" + standard, "--host_cxxopt=" + standard])
        for key, value in {
            "parallel_communicator_cxx_standard": s["standard"],
            "build_shared_libs": s["linkage"] == "shared",
            "parallel_communicator_enable_mpi": s["mpi"],
        }.items():
            self.flags.append(f"--define={key}={str(value).lower()}")
        self.targets = self.options.target or ["//..."]

    def run(
        self,
        action: str,
        extra: Sequence[str] = (),
        targets: bool = True,
        capture: bool = False,
    ) -> subprocess.CompletedProcess[str]:
        command = (
            self.prefix
            + [action]
            + (self.flags if action != "clean" else [])
            + list(extra)
        )
        if targets:
            command.extend(["--", *self.targets])
        print("Running:", subprocess.list2cmdline(command), flush=True)
        return subprocess.run(
            command, cwd=self.root, check=True, text=True, capture_output=capture
        )

    def info(self, key: str) -> str:
        return self.run("info", [key], targets=False, capture=True).stdout.strip()

    def llvm_tool(self, name: str) -> str:
        pair = compiler_pair(self.settings["compiler"])
        resolved = shutil.which(pair[0]) if pair else None
        if resolved:
            sibling = Path(resolved).resolve().with_name(name)
            if sibling.is_file():
                return str(sibling)
        if sys.platform == "darwin":
            result = subprocess.run(
                ["xcrun", "--find", name], check=True, text=True, capture_output=True
            )
            return result.stdout.strip()
        tool = shutil.which(name)
        if tool is not None:
            return tool
        raise RuntimeError(f"{name} is required to collect Clang coverage")

    def coverage(self) -> None:
        clang = "clang" in self.settings["compiler"].lower()
        extra = [
            "--combined_report=lcov",
            "--instrumentation_filter=^//",
            "--instrument_test_targets",
            "--cache_test_results=no",
            "--test_output=" + self.settings["test_output"],
        ]
        if clang:
            # Linux otherwise defaults to gcov instrumentation, even with Clang.
            # Export LCOV inside the test action, before sandbox cleanup removes
            # the raw profiles. GCOV is Bazel's merge-tool path for LLVM too.
            self.flags.extend(
                [
                    "--repo_env=BAZEL_USE_LLVM_NATIVE_COVERAGE=1",
                    "--repo_env=GCOV=" + self.llvm_tool("llvm-profdata"),
                    "--repo_env=BAZEL_LLVM_COV=" + self.llvm_tool("llvm-cov"),
                    # Match Bazel's workspace-relative source manifest on macOS.
                    "--copt=-fcoverage-compilation-dir=.",
                ]
            )
            extra.extend(
                [
                    "--experimental_use_llvm_covmap",
                    "--experimental_generate_llvm_lcov",
                ]
            )
        coverage_dir = Path(self.info("output_path")) / "_coverage"
        coverage_dir.mkdir(parents=True, exist_ok=True)
        combined = coverage_dir / "_coverage_report.dat"
        report = coverage_dir / "parallel_communicator.lcov" if clang else combined
        # Never accept a report left by an earlier invocation.
        combined.unlink(missing_ok=True)
        report.unlink(missing_ok=True)
        self.run("coverage", extra)
        content = combined.read_text(encoding="utf-8") if combined.is_file() else ""
        content = re.sub(
            r"^SF:.*?/execroot/[^/]+/",
            "SF:" + str(self.root) + "/",
            content,
            flags=re.MULTILINE,
        )
        if not valid_lcov(content):
            raise RuntimeError("Coverage collection produced no usable LCOV records")
        report.write_text(content, encoding="utf-8")
        print("Coverage report:", report)
        genhtml = shutil.which("genhtml")
        if genhtml:
            subprocess.run(
                [
                    genhtml,
                    str(report),
                    "--output-directory",
                    str(coverage_dir / "html"),
                    "--ignore-errors",
                    "inconsistent,corrupt,unsupported",
                ],
                check=True,
            )

    def execute(self) -> int:
        if "clean" in self.actions:
            self.run("clean", targets=False)
        if "coverage" in self.actions:
            self.coverage()
        else:
            if "config" in self.actions and not self.actions & {"build", "test"}:
                self.run("build", ["--nobuild"])
            if "build" in self.actions:
                self.run("build")
            if "test" in self.actions:
                self.run("test", ["--test_output=" + self.settings["test_output"]])
        return 0


def dispatch(arguments: list[str], root: Path | None = None) -> int | None:
    # Keep the existing explicit raw-command escape hatch, with normal failure
    # propagation.
    if arguments[:1] == ["--"]:
        executable = shutil.which("bazelisk") or shutil.which("bazel")
        if not executable:
            print("Install bazelisk or bazel")
            return 1
        prefix = [executable]
        if executable.lower().endswith((".cmd", ".bat")):
            prefix = ["cmd.exe", "/c", executable]
        try:
            return subprocess.run(prefix + arguments[1:], check=True).returncode
        except subprocess.CalledProcessError as error:
            return error.returncode
    try:
        return BazelBuild(arguments, root).execute()
    except subprocess.CalledProcessError as error:
        if error.stderr:
            print(error.stderr)
        return error.returncode
    except (OSError, ValueError, RuntimeError) as error:
        print(f"Bazel setup failed: {error}")
        return 1
