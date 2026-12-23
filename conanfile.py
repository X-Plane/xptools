from conan import ConanFile
from conan.tools.files import copy
from conan.tools.cmake import CMakeDeps, CMakeToolchain, cmake_layout
class XPToolsRecipe(ConanFile):
    settings = "os", "compiler", "build_type", "arch"
    generators = "CMakeDeps"

    # proj needs force because libgeotiff asks for an older proj. Use force, not override:
    # for some reason override causes the include directories to not be set properly on linux only.
    def requirements(self):
        self.requires("opengl/system")
        self.requires("glu/system")
        self.requires("bzip2/1.0.8")
        self.requires("expat/2.11.0")
        self.requires("libsquish/1.15")
        self.requires("libgeotiff/1.7.4")
        self.requires("proj/9.7.0", force=True)
        self.requires("freetype/2.15.0")
        self.requires("libtiff/4.7.2")
        self.requires("libjpeg/9f")
        self.requires("zlib/1.4")
        self.requires("libpng/1.6.59")
        self.requires("shapelib/1.6.1")
        self.requires("libcurl/8.24.0")    # 8.23 is the first to build against the macOS 27 SDK (pipe2)
        self.requires("glew/2.2.0")
        self.requires("jsoncpp/1.9.8")
        self.requires("cpp-httplib/0.56.0")
        if self.settings.os == "Linux":
            self.requires("fltk/1.4.5")
            self.requires("egl/system")

    def configure(self):
        self.options["libpng"].shared = False
        self.options["zlib"].shared = False
        self.options["libpng"].with_zlib = True
        self.options["glew"].shared = False
        self.options["glew"].with_glu = "system"
        self.options["proj"].build_executables = False
        # WED's MCP server only listens on localhost: no TLS, compression, or async DNS needed.
        self.options["cpp-httplib"].use_non_blocking_getaddrinfo = False
        self.options["cpp-httplib"].use_macos_keychain_certs = False

        if self.settings.os == "Windows":
            self.options["libcurl"].with_ssl = "schannel"

    def layout(self):
        cmake_layout(self)

    def generate(self):
        tc = CMakeToolchain(self)
        tc.generate()
