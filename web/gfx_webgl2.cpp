#include "gfx_backend.hpp"
#include <GLES3/gl3.h>
#include <emscripten/html5.h>
#include <cstdio>
#include <cstring>

namespace {

static const char* kVertSrc = R"(#version 300 es
precision highp float;

layout(location = 0) in vec3 inPos;
layout(location = 1) in vec3 inNrm;
layout(location = 2) in vec4 inClr;

uniform mat4 uProjection;
uniform mat4 uModelView;
uniform vec3 uLightVec;
uniform vec3 uLightColor;
uniform vec3 uAmbientColor;
uniform vec4 uTintColor;
uniform vec3 uFogColor;
uniform vec3 uFogParams; // x=fogStart, y=invFogRange, z=unlitFlag

out vec4 vColor;

void main() {
    vec4 viewPos = uModelView * vec4(inPos, 1.0);
    gl_Position = uProjection * viewPos;

    vec3 n = (uModelView * vec4(inNrm, 0.0)).xyz;
    float nLen = max(0.0001, length(n));
    n /= nLen;

    float ndl = max(0.0, dot(uLightVec, n));
    vec3 lit = uAmbientColor + uLightColor * ndl;
    lit = mix(lit, vec3(1.0), uFogParams.z);

    vec4 col = inClr * uTintColor;
    col.rgb *= lit;

    float dist = -viewPos.z;
    float fogFactor = clamp((dist - uFogParams.x) * uFogParams.y, 0.0, 1.0);
    col.rgb = mix(col.rgb, uFogColor, fogFactor);

    vColor = clamp(col, 0.0, 1.0);
}
)";

static const char* kFragSrc = R"(#version 300 es
precision mediump float;

in vec4 vColor;
out vec4 fragColor;

void main() {
    fragColor = vColor;
}
)";

static GLuint compileShader(GLenum type, const char* src) {
    GLuint sh = glCreateShader(type);
    glShaderSource(sh, 1, &src, nullptr);
    glCompileShader(sh);
    GLint ok = 0;
    glGetShaderiv(sh, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[512];
        glGetShaderInfoLog(sh, sizeof(log), nullptr, log);
        printf("[WebGL2] Shader compile error: %s\n", log);
        glDeleteShader(sh);
        return 0;
    }
    return sh;
}

static GLuint g_vao = 0;
static EMSCRIPTEN_WEBGL_CONTEXT_HANDLE g_ctx = 0;

static void uploadModelLibrary(GfxBackend& gfx, ModelLibrary& ml) {
    gfx.uploadMesh(ml.unitBox);
    gfx.uploadMesh(ml.unitPlane);
    gfx.uploadMesh(ml.unitCone);
    gfx.uploadMesh(ml.mazeWall);
    gfx.uploadMesh(ml.pelletSmall);
    gfx.uploadMesh(ml.pelletPower);
    gfx.uploadMesh(ml.pacMan);
    gfx.uploadMesh(ml.fruit);
    gfx.uploadMesh(ml.ghostBlinky);
    gfx.uploadMesh(ml.ghostPinky);
    gfx.uploadMesh(ml.ghostInky);
    gfx.uploadMesh(ml.ghostClyde);
}

static void deleteModelLibrary(GfxBackend& gfx, ModelLibrary& ml) {
    gfx.deleteMesh(ml.unitBox);
    gfx.deleteMesh(ml.unitPlane);
    gfx.deleteMesh(ml.unitCone);
    gfx.deleteMesh(ml.mazeWall);
    gfx.deleteMesh(ml.pelletSmall);
    gfx.deleteMesh(ml.pelletPower);
    gfx.deleteMesh(ml.pacMan);
    gfx.deleteMesh(ml.fruit);
    gfx.deleteMesh(ml.ghostBlinky);
    gfx.deleteMesh(ml.ghostPinky);
    gfx.deleteMesh(ml.ghostInky);
    gfx.deleteMesh(ml.ghostClyde);
}

static void bindGpuBuffer(uint32_t handle, uint32_t& bound) {
    if (bound == handle) return;
    glBindBuffer(GL_ARRAY_BUFFER, (GLuint)handle);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vtx3D), (const void*)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vtx3D), (const void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, sizeof(Vtx3D), (const void*)(6 * sizeof(float)));
    bound = handle;
}

} // namespace

bool GfxBackend::init(ModelLibrary& models) {
    m_models = &models;

    EmscriptenWebGLContextAttributes attrs;
    emscripten_webgl_init_context_attributes(&attrs);
    attrs.majorVersion = 2;
    attrs.minorVersion = 0;
    attrs.alpha = EM_FALSE;
    attrs.depth = EM_TRUE;
    attrs.stencil = EM_FALSE;
    attrs.antialias = EM_FALSE;
    attrs.preserveDrawingBuffer = EM_FALSE;
    attrs.enableExtensionsByDefault = EM_TRUE;

    g_ctx = emscripten_webgl_create_context("#webgl-canvas", &attrs);
    if (g_ctx <= 0) {
        printf("[WebGL2] Failed to create context (%ld)\n", (long)g_ctx);
        return false;
    }
    emscripten_webgl_make_context_current(g_ctx);

    GLuint vs = compileShader(GL_VERTEX_SHADER, kVertSrc);
    GLuint fs = compileShader(GL_FRAGMENT_SHADER, kFragSrc);
    if (!vs || !fs) return false;

    GLuint prog = glCreateProgram();
    glAttachShader(prog, vs);
    glAttachShader(prog, fs);
    glLinkProgram(prog);
    glDeleteShader(vs);
    glDeleteShader(fs);

    GLint linked = 0;
    glGetProgramiv(prog, GL_LINK_STATUS, &linked);
    if (!linked) {
        char log[512];
        glGetProgramInfoLog(prog, sizeof(log), nullptr, log);
        printf("[WebGL2] Program link error: %s\n", log);
        glDeleteProgram(prog);
        return false;
    }
    m_program = prog;
    glUseProgram(m_program);

    m_uProjection   = glGetUniformLocation(m_program, "uProjection");
    m_uModelView    = glGetUniformLocation(m_program, "uModelView");
    m_uLightVec     = glGetUniformLocation(m_program, "uLightVec");
    m_uLightColor   = glGetUniformLocation(m_program, "uLightColor");
    m_uAmbientColor = glGetUniformLocation(m_program, "uAmbientColor");
    m_uTintColor    = glGetUniformLocation(m_program, "uTintColor");
    m_uFogColor     = glGetUniformLocation(m_program, "uFogColor");
    m_uFogParams    = glGetUniformLocation(m_program, "uFogParams");

    glGenVertexArrays(1, &g_vao);
    glBindVertexArray(g_vao);

    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glFrontFace(GL_CCW);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    uploadModelLibrary(*this, models);
    return true;
}

void GfxBackend::shutdown(ModelLibrary& models) {
    deleteModelLibrary(*this, models);
    if (g_vao) {
        glDeleteVertexArrays(1, &g_vao);
        g_vao = 0;
    }
    if (m_program) {
        glDeleteProgram(m_program);
        m_program = 0;
    }
    if (g_ctx > 0) {
        emscripten_webgl_destroy_context(g_ctx);
        g_ctx = 0;
    }
    m_models = nullptr;
}

bool GfxBackend::uploadMesh(VboMesh& mesh) {
    if (!mesh.vbo || mesh.vertexCount == 0) return false;
    GLuint id = 0;
    glGenBuffers(1, &id);
    glBindBuffer(GL_ARRAY_BUFFER, id);
    glBufferData(GL_ARRAY_BUFFER, mesh.vertexCount * sizeof(Vtx3D), mesh.vbo, GL_STATIC_DRAW);
    mesh.gpuHandle = (uint32_t)id;
    return id != 0;
}

void GfxBackend::deleteMesh(VboMesh& mesh) {
    if (mesh.gpuHandle != 0) {
        GLuint id = (GLuint)mesh.gpuHandle;
        glDeleteBuffers(1, &id);
        mesh.gpuHandle = 0;
    }
}

void GfxBackend::beginFrame(int width, int height, float r, float g, float b) {
    glViewport(0, 0, width, height);
    glClearColor(r, g, b, 1.0f);
    glDepthMask(GL_TRUE);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glUseProgram(m_program);
    glBindVertexArray(g_vao);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glEnable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    m_boundGpuHandle = 0;
}

void GfxBackend::setProjection(float fovDeg, float aspect, float nearZ, float farZ, float eyeIod) {
    (void)eyeIod;
    GfxMtx proj;
    gfxMtxPerspective(proj, fovDeg, aspect, nearZ, farZ);
    glUniformMatrix4fv(m_uProjection, 1, GL_FALSE, proj.m);
}

void GfxBackend::setLighting(float lx, float ly, float lz,
                             float lr, float lg, float lb,
                             float ar, float ag, float ab,
                             float fr, float fg, float fb) {
    glUniform3f(m_uLightVec, lx, ly, lz);
    glUniform3f(m_uLightColor, lr, lg, lb);
    glUniform3f(m_uAmbientColor, ar, ag, ab);
    glUniform3f(m_uFogColor, fr, fg, fb);
}

void GfxBackend::drawMesh(const VboMesh& mesh, const GfxMtx& mv,
                          float tintR, float tintG, float tintB, float tintA,
                          bool unlit) {
    if (mesh.gpuHandle == 0 || mesh.vertexCount == 0) return;
    bindGpuBuffer(mesh.gpuHandle, m_boundGpuHandle);
    glUniformMatrix4fv(m_uModelView, 1, GL_FALSE, mv.m);
    glUniform4f(m_uTintColor, tintR * m_fadeMult, tintG * m_fadeMult, tintB * m_fadeMult, tintA);
    glUniform3f(m_uFogParams, 20.0f, 1.0f / 55.0f, unlit ? 1.0f : 0.0f);
    glDrawArrays(GL_TRIANGLES, 0, (GLsizei)mesh.vertexCount);
}
