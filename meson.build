# SPDX-License-Identifier: MIT
# Meson support: use strictnum as a subproject (wrap) or install it.
#
#   strictnum_dep = dependency('strictnum', fallback: ['strictnum', 'strictnum_dep'])
#
# The version below must match STRICTNUM_VERSION_* in strictnum.h;
# tests/check_release_metadata.sh fails the build if it does not.
project('strictnum', 'c',
  version: '1.0.2',
  license: 'MIT',
  meson_version: '>=0.54.0',
  default_options: ['warning_level=3'])

strictnum_inc = include_directories('.')

# Header-only: the dependency carries only the include directory.
strictnum_dep = declare_dependency(
  include_directories: strictnum_inc,
  version: meson.project_version())

meson.override_dependency('strictnum', strictnum_dep)

install_headers('strictnum.h', subdir: 'strictnum')

pkg = import('pkgconfig')
pkg.generate(
  name: 'strictnum',
  description: 'Strict, portable integer parsing for C and C++ (single header)',
  version: meson.project_version(),
  subdirs: ['strictnum'],
  url: 'https://github.com/Bombay-Boyz/strictnum')
