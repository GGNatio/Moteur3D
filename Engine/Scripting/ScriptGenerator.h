#pragma once

#include <string>
#include <filesystem>

namespace Engine {

/// Generates .h / .cpp script files for entities
class ScriptGenerator {
public:
    /// Generate a script file pair from a class name.
    /// Returns true if files were created successfully.
    static bool generate(const std::string& scriptsDir,
                         const std::string& className);

    /// Returns the header content for a script class
    static std::string generateHeader(const std::string& className);

    /// Returns the cpp content for a script class
    static std::string generateSource(const std::string& className);
};

} // namespace Engine

