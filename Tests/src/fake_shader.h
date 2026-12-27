#pragma once

#include <string>
#include <unordered_map>
#include <vector>

#include <Graphics/Material.h>
#include <Graphics/Shader.h>

class FakeShader : public Thane::Shader {
public:
    void AddValue(const std::string& name, Thane::ShaderUniformType type, uint32_t size) {
        Thane::ShaderBuffer& buffer = m_Buffers[Thane::Material::BufferName];
        buffer.Uniforms[name] = Thane::ShaderUniform(name, type, size, buffer.Size);
        buffer.Size += size;
    }

    void AddTexture(const std::string& name) {
        m_Textures[name] = Thane::ShaderResourceDeclaration(name, (uint32_t)m_Textures.size(), 1);
    }

    void Bind() override {}
    void Unbind() override {}
    void Reload(bool forceReload) override {}

    void AddShaderReloadedCallback(const ShaderReloadedCallback& callback) override {}
    bool HasUniformBuffer(const std::string& name) const override { return m_UniformBuffers.count(name) > 0; }
    void SetUniformBuffer(const std::string& name, const void* data, uint32_t size) override {
        const float* values = static_cast<const float*>(data);
        m_UniformBuffers.at(name).assign(values, values + size / sizeof(float));
    }

    void AddUniformBuffer(const std::string& name) { m_UniformBuffers[name] = {}; }
    const std::vector<float>& GetUniformBuffer(const std::string& name) const { return m_UniformBuffers.at(name); }

    void SetUniform(const std::string name, const int& value) override {}
    void SetUniform(const std::string name, int* values, int count) override {}
    void SetUniform(const std::string name, const float& value) override {}
    void SetUniform(const std::string name, const Thane::Vec2f& value) override {}
    void SetUniform(const std::string name, const Thane::Vec3f& value) override {}
    void SetUniform(const std::string name, const Thane::Vec4f& value) override {}
    void SetUniform(const std::string name, const Thane::Mat3f& value) override {}
    void SetUniform(const std::string name, const Thane::Mat4f& value) override {}

    const std::string& GetName() const override { return m_Name; }
    const std::string& GetPath() const override { return m_Name; }

    const std::unordered_map<std::string, Thane::ShaderBuffer>& GetShaderBuffers() const override { return m_Buffers; }
    const std::unordered_map<std::string, Thane::ShaderResourceDeclaration>& GetResources() const override { return m_Textures; }

private:
    std::string m_Name = "Fake";
    std::unordered_map<std::string, std::vector<float>> m_UniformBuffers;

    std::unordered_map<std::string, Thane::ShaderBuffer> m_Buffers;
    std::unordered_map<std::string, Thane::ShaderResourceDeclaration> m_Textures;
};
