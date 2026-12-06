#pragma once
#include <string>
#include <glad/gl.h>
#include <glm/glm.hpp>

class Shader {
    public:
        unsigned int ID;

        Shader(const std::string& vertexPath, const std::string& fragmentPath);
        ~Shader();

        // Owns a GL program handle: copying would delete it twice.
        Shader(const Shader&) = delete;
        Shader& operator=(const Shader&) = delete;

        void use() const;
        void setMat4(const std::string& name, const glm::mat4& mat) const;
        void setInt(const std::string& name, int value) const;
        void setFloat(const std::string& name, float value) const;
        void setVec3(const std::string& name, const glm::vec3& vec) const;
};
