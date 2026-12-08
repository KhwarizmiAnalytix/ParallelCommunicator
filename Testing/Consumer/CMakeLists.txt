# SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

# Installed-package consumer smoke test. Not part of the main build: after
# `python3 Scripts/setup.py install --install-prefix <prefix>`, configure it
# with `cmake -S Testing/Consumer -B <build> -DCMAKE_PREFIX_PATH=<prefix>`.
cmake_minimum_required(VERSION 3.16)
project(ParallelCommunicatorConsumer LANGUAGES CXX)

find_package(ParallelCommunicator REQUIRED)

add_executable(consumer_smoke smoke.cxx)
target_link_libraries(consumer_smoke PRIVATE ParallelCommunicator::ParallelApi)
set_target_properties(
  consumer_smoke PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON
                            CXX_EXTENSIONS OFF
)

enable_testing()
add_test(NAME consumer_smoke COMMAND consumer_smoke)
