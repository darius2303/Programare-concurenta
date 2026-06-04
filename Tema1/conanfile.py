from conan import ConanFile

class Tema1Conan(ConanFile):
    name = "tema1"
    version = "1.0"
    settings = "os", "arch", "compiler", "build_type"
    requires = ( "argtable3/3.3.1", "libconfig/1.7.3" )
    generators = "CMakeDeps", "CMakeToolchain"