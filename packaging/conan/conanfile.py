"""Conan 2 recipe for strictnum, tested in-tree against the checked-out source.

This recipe builds from the repository it lives in (export_sources), so CI can
verify it on every commit. The ConanCenter recipe is different only in
source(): see packaging/README.md for the release procedure.
"""
import os
import re

from conan import ConanFile
from conan.tools.cmake import CMake, cmake_layout
from conan.tools.files import copy, load


class StrictnumConan(ConanFile):
    name = "strictnum"
    description = "Strict fixed-width integer parsing in a single C/C++ header"
    license = "MIT"
    url = "https://github.com/Bombay-Boyz/strictnum"
    homepage = "https://github.com/Bombay-Boyz/strictnum"
    topics = ("parsing", "integer", "header-only", "c", "c89", "strict")
    package_type = "header-library"
    settings = "os", "arch", "compiler", "build_type"
    generators = "CMakeToolchain"
    no_copy_source = True

    def set_version(self):
        header = load(self, os.path.join(self.recipe_folder, "..", "..", "strictnum.h"))
        parts = [re.search(r"#define STRICTNUM_VERSION_%s\s+(\d+)" % p, header).group(1)
                 for p in ("MAJOR", "MINOR", "PATCH")]
        self.version = ".".join(parts)

    def export_sources(self):
        root = os.path.join(self.recipe_folder, "..", "..")
        for item in ("strictnum.h", "LICENSE", "CMakeLists.txt"):
            copy(self, item, src=root, dst=self.export_sources_folder)
        copy(self, "*", src=os.path.join(root, "cmake"),
             dst=os.path.join(self.export_sources_folder, "cmake"))

    def layout(self):
        cmake_layout(self)

    def package_id(self):
        self.info.clear()

    def build(self):
        cmake = CMake(self)
        cmake.configure(variables={"STRICTNUM_BUILD_TESTS": "OFF", "STRICTNUM_INSTALL": "ON"})

    def package(self):
        copy(self, "LICENSE", src=self.source_folder,
             dst=os.path.join(self.package_folder, "licenses"))
        cmake = CMake(self)
        cmake.install()

    def package_info(self):
        self.cpp_info.set_property("cmake_file_name", "strictnum")
        self.cpp_info.set_property("cmake_target_name", "strictnum::strictnum")
        self.cpp_info.set_property("pkg_config_name", "strictnum")
        # Both spellings work: "strictnum.h" and <strictnum/strictnum.h>.
        self.cpp_info.includedirs = ["include", os.path.join("include", "strictnum")]
        self.cpp_info.bindirs = []
        self.cpp_info.libdirs = []
