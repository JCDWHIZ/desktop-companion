#include "character/RobotItem.h"

#include <QFile>
#include <QMatrix4x4>
#include <QQuickWindow>

#include <rhi/qrhi.h>

#include <algorithm>
#include <cstring>
#include <memory>
#include <vector>

namespace {
constexpr int maxQuads = 40;
constexpr int quadVertices = 6;

struct SceneUniforms {
    float viewProjection[16];
    float camera[4];
    float viewport[4];
    float face[10][4];
    float look[4];
    float bones[robot::BoneCount][16];
};
static_assert(sizeof(SceneUniforms) % 16 == 0);

struct FxVertex { float x, y, z, u, v, kind, alpha; };

struct MeshHeader { char magic[4]; quint32 vertices, indices, ranges; };
struct MeshRange { quint32 bone, first, count; };   // bone 0 is the robot himself, always drawn
constexpr quint32 meshStride = 28;

QShader loadShader(const char* name)
{
    QFile file(QStringLiteral(":/robot/%1.qsb").arg(QLatin1StringView(name)));
    if (!file.open(QIODevice::ReadOnly)) {
        qWarning("Robot shader %s is missing", name);
        return {};
    }
    const auto shader = QShader::fromSerialized(file.readAll());
    if (!shader.isValid()) qWarning("Robot shader %s could not be read", name);
    return shader;
}

// Writes the five morphable strokes: two eyes, two brows, mouth.
void writeFace(const robot::Pose& p, SceneUniforms& u)
{
    using namespace robot;
    const float gx = p[GazeX], gy = p[GazeY];
    const float blink = clamp01(p[Blink]);
    const auto set = [&](int i, float x, float y, float w, float tilt, float bow, float h, float thick) {
        const float a[4]{x, y, w, radians(tilt)}, b[4]{bow, std::fmax(h, 0.0f), thick, 1};
        std::memcpy(u.face[i * 2], a, sizeof a);
        std::memcpy(u.face[i * 2 + 1], b, sizeof b);
    };
    const auto mix = [](float a, float b, float t) { return a + (b - a) * t; };
    for (int i = 0; i < 2; ++i) {
        const float side = i == 0 ? -1.0f : 1.0f;
        const float height = mix(p[EyeH], 0.012f, blink);
        set(i, side * 0.43f + gx, -0.25f + gy - 0.03f * blink, mix(p[EyeW], 0.20f, blink), side * p[EyeTilt],
            mix(p[EyeM], -0.07f, blink), height, 0.012f * (1 - smooth(0.05f, 0.14f, height)));
        set(2 + i, side * 0.44f + gx * 0.6f, 0.20f + p[BrowY] + gy * 0.6f - 0.02f * blink, 0.125f,
            -side * p[BrowTilt], p[BrowM], 0.006f, 0.017f);
    }
    set(4, p[MouthX] + gx * 0.8f, -0.50f + gy * 0.8f, p[MouthW], 0, p[MouthM], p[MouthH],
        0.018f * (1 - 0.85f * smooth(0.03f, 0.09f, p[MouthH])));
    u.look[0] = gx; u.look[1] = gy; u.look[2] = clamp01(p[Blush]); u.look[3] = 0;
}

class RobotRenderer final : public QQuickRhiItemRenderer {
protected:
    void initialize(QRhiCommandBuffer* commands) override
    {
        if (rhi_ != rhi()) { rhi_ = rhi(); body_.reset(); vertices_.reset(); }
        const int samples = renderTarget()->sampleCount();
        if (samples != samples_) { body_.reset(); samples_ = samples; }

        if (!vertices_) createBuffers(commands);
        if (!body_ && vertices_) createPipelines();
    }

    void synchronize(QQuickRhiItem* item) override
    {
        const auto& animator = static_cast<RobotItem*>(item)->animator();
        const auto& skeleton = animator.skeleton();
        const auto& pose = animator.pose();
        for (int i = 0; i < robot::BoneCount; ++i)
            skeleton.bones[static_cast<std::size_t>(i)].write(uniforms_.bones[i]);
        writeFace(pose, uniforms_);
        uniforms_.viewport[3] = pose[robot::Glow];

        const auto quads = animator.effects();
        quadCount_ = 0;
        shadowCount_ = 0;
        fx_.clear();
        for (const auto& quad : quads) {
            if (quad.alpha < 0.004f || quadCount_ == maxQuads) continue;
            const float c = std::cos(robot::radians(quad.rotation)), s = std::sin(robot::radians(quad.rotation));
            constexpr float corners[quadVertices][2]{{-1, -1}, {1, -1}, {1, 1}, {-1, -1}, {1, 1}, {-1, 1}};
            for (const auto& k : corners) {
                const float x = k[0] * quad.halfWidth, y = k[1] * quad.halfHeight;
                fx_.push_back({quad.centre.x + c * x - s * y, quad.centre.y + s * x + c * y, quad.centre.z,
                               k[0], k[1], static_cast<float>(quad.kind), quad.alpha});
            }
            ++quadCount_;
            if (quad.kind == robot::FxQuad::Shadow) ++shadowCount_;
        }
    }

    void render(QRhiCommandBuffer* commands) override
    {
        const QSize size = renderTarget()->pixelSize();
        if (body_) uploadCamera(size);
        auto* updates = rhi_->nextResourceUpdateBatch();
        if (body_) {
            updates->updateDynamicBuffer(uniformBuffer_.get(), 0, sizeof uniforms_, &uniforms_);
            if (!fx_.empty())
                updates->updateDynamicBuffer(fxBuffer_.get(), 0, quint32(fx_.size() * sizeof(FxVertex)), fx_.data());
        }
        commands->beginPass(renderTarget(), Qt::transparent, {1.0f, 0}, updates);
        if (body_) {
            const QRhiViewport viewport(0, 0, float(size.width()), float(size.height()));
            const auto drawFx = [&](int first, int count) {
                if (count <= 0) return;
                commands->setGraphicsPipeline(effects_.get());
                commands->setViewport(viewport);
                commands->setShaderResources();
                const QRhiCommandBuffer::VertexInput input(fxBuffer_.get(), 0);
                commands->setVertexInput(0, 1, &input);
                commands->draw(quint32(count * quadVertices), 1, quint32(first * quadVertices));
            };
            drawFx(0, shadowCount_);
            for (auto* pipeline : {body_.get(), ink_.get()}) {
                commands->setGraphicsPipeline(pipeline);
                commands->setViewport(viewport);
                commands->setShaderResources();
                const QRhiCommandBuffer::VertexInput input(vertices_.get(), 0);
                commands->setVertexInput(0, 1, &input, indices_.get(), 0, QRhiCommandBuffer::IndexUInt16);
                for (const auto& range : ranges_) {
                    const float* axis = uniforms_.bones[range.bone];
                    if (range.bone == 0 || std::fabs(axis[0]) + std::fabs(axis[1]) + std::fabs(axis[2]) > 0.02f)
                        commands->drawIndexed(range.count, 1, range.first);
                }
            }
            drawFx(shadowCount_, quadCount_ - shadowCount_);
        }
        commands->endPass();
    }

private:
    void createBuffers(QRhiCommandBuffer* commands)
    {
        QFile file(QStringLiteral(":/robot/robot.mesh"));
        if (!file.open(QIODevice::ReadOnly)) { qWarning("Robot mesh is missing"); return; }
        const QByteArray data = file.readAll();
        MeshHeader header{};
        if (data.size() < qsizetype(sizeof header)) { qWarning("Robot mesh is truncated"); return; }
        std::memcpy(&header, data.constData(), sizeof header);
        const quint64 vertexBytes = quint64(header.vertices) * meshStride, indexBytes = quint64(header.indices) * 2;
        const quint64 rangeBytes = quint64(header.ranges) * sizeof(MeshRange), body = sizeof header + rangeBytes;
        bool valid = std::memcmp(header.magic, "RBM2", 4) == 0 && quint64(data.size()) == body + vertexBytes + indexBytes;
        if (valid) {
            ranges_.resize(header.ranges);
            std::memcpy(ranges_.data(), data.constData() + sizeof header, rangeBytes);
            valid = std::all_of(ranges_.begin(), ranges_.end(), [&header](const MeshRange& range) {
                return range.bone < quint32(robot::BoneCount) && quint64(range.first) + range.count <= header.indices;
            });
        }
        if (!valid) { qWarning("Robot mesh is not a valid RBM2 file"); return; }
        vertices_.reset(rhi_->newBuffer(QRhiBuffer::Immutable, QRhiBuffer::VertexBuffer, quint32(vertexBytes)));
        indices_.reset(rhi_->newBuffer(QRhiBuffer::Immutable, QRhiBuffer::IndexBuffer, quint32(indexBytes)));
        fxBuffer_.reset(rhi_->newBuffer(QRhiBuffer::Dynamic, QRhiBuffer::VertexBuffer,
                                        maxQuads * quadVertices * sizeof(FxVertex)));
        uniformBuffer_.reset(rhi_->newBuffer(QRhiBuffer::Dynamic, QRhiBuffer::UniformBuffer, sizeof uniforms_));
        if (!vertices_->create() || !indices_->create() || !fxBuffer_->create() || !uniformBuffer_->create()) {
            qWarning("Robot buffers could not be created");
            vertices_.reset();
            return;
        }
        auto* updates = rhi_->nextResourceUpdateBatch();
        updates->uploadStaticBuffer(vertices_.get(), 0, quint32(vertexBytes), data.constData() + body);
        updates->uploadStaticBuffer(indices_.get(), 0, quint32(indexBytes), data.constData() + body + vertexBytes);
        commands->resourceUpdate(updates);

        bindings_.reset(rhi_->newShaderResourceBindings());
        bindings_->setBindings({QRhiShaderResourceBinding::uniformBuffer(
            0, QRhiShaderResourceBinding::VertexStage | QRhiShaderResourceBinding::FragmentStage, uniformBuffer_.get())});
        bindings_->create();
    }

    std::unique_ptr<QRhiGraphicsPipeline> createPipeline(const char* vertex, const char* fragment,
                                                         const QRhiVertexInputLayout& layout,
                                                         QRhiGraphicsPipeline::CullMode cull, bool overlay)
    {
        std::unique_ptr<QRhiGraphicsPipeline> pipeline(rhi_->newGraphicsPipeline());
        pipeline->setShaderStages({{QRhiShaderStage::Vertex, loadShader(vertex)},
                                   {QRhiShaderStage::Fragment, loadShader(fragment)}});
        pipeline->setVertexInputLayout(layout);
        pipeline->setShaderResourceBindings(bindings_.get());
        pipeline->setRenderPassDescriptor(renderTarget()->renderPassDescriptor());
        pipeline->setSampleCount(samples_);
        pipeline->setCullMode(cull);
        pipeline->setDepthTest(!overlay);
        pipeline->setDepthWrite(!overlay);
        if (overlay) {
            QRhiGraphicsPipeline::TargetBlend blend;    // defaults to premultiplied alpha
            blend.enable = true;
            pipeline->setTargetBlends({blend});
        }
        if (!pipeline->create()) { qWarning("Robot pipeline %s could not be created", fragment); return {}; }
        return pipeline;
    }

    void createPipelines()
    {
        QRhiVertexInputLayout mesh;
        mesh.setBindings({{meshStride}});
        mesh.setAttributes({{0, 0, QRhiVertexInputAttribute::Float3, 0},
                            {0, 1, QRhiVertexInputAttribute::Float3, 12},
                            {0, 2, QRhiVertexInputAttribute::UNormByte4, 24}});
        QRhiVertexInputLayout quads;
        quads.setBindings({{sizeof(FxVertex)}});
        quads.setAttributes({{0, 0, QRhiVertexInputAttribute::Float3, 0},
                             {0, 1, QRhiVertexInputAttribute::Float4, 12}});
        ink_ = createPipeline("ink.vert", "ink.frag", mesh, QRhiGraphicsPipeline::Front, false);
        effects_ = createPipeline("fx.vert", "fx.frag", quads, QRhiGraphicsPipeline::None, true);
        body_ = createPipeline("robot.vert", "robot.frag", mesh, QRhiGraphicsPipeline::Back, false);
        if (!ink_ || !effects_) body_.reset();
    }

    void uploadCamera(QSize size)
    {
        // A long lens keeps the drawing-like look.
        constexpr float distance = 17.0f;
        using robot::View::floorMargin;
        const float aspect = float(size.width()) / float(std::max(size.height(), 1));
        const float high = std::max(robot::View::height, robot::View::width / aspect);
        const float centre = high / 2 - floorMargin;
        QMatrix4x4 projection = rhi_->clipSpaceCorrMatrix();
        projection.perspective(2 * qRadiansToDegrees(std::atan(high / 2 / distance)), aspect, 8, 30);
        projection.translate(0, -centre, -distance);
        std::memcpy(uniforms_.viewProjection, projection.constData(), sizeof uniforms_.viewProjection);
        const float camera[4]{0, centre, distance, 1};
        std::memcpy(uniforms_.camera, camera, sizeof camera);
        uniforms_.viewport[0] = float(size.width());
        uniforms_.viewport[1] = float(size.height());
        uniforms_.viewport[2] = float(size.height()) / high * 0.030f;
    }

    QRhi* rhi_{nullptr};
    int samples_{0};
    std::unique_ptr<QRhiBuffer> vertices_, indices_, fxBuffer_, uniformBuffer_;
    std::unique_ptr<QRhiShaderResourceBindings> bindings_;
    std::unique_ptr<QRhiGraphicsPipeline> body_, ink_, effects_;
    std::vector<MeshRange> ranges_;
    SceneUniforms uniforms_{};
    std::vector<FxVertex> fx_;
    int quadCount_{0}, shadowCount_{0};
};

AnimationClip clipFromName(const QString& name)
{
    return animationClipFromName(name.toStdString()).value_or(AnimationClip::Neutral);
}
} // namespace

RobotItem::RobotItem(QQuickItem* parent) : QQuickRhiItem(parent)
{
    setSampleCount(4);
    setAlphaBlending(true);
    timer_.setTimerType(Qt::PreciseTimer);
    connect(&timer_, &QTimer::timeout, this, &RobotItem::tick);
    updateTimer();
}

QQuickRhiItemRenderer* RobotItem::createRenderer() { return new RobotRenderer; }

void RobotItem::setAnimationClip(const QString& name)
{
    if (name == clipName_) return;
    clipName_ = name;
    animator_.setClip(clipFromName(name));
    emit animationClipChanged();
    updateTimer();
}

void RobotItem::setPaused(bool paused)
{
    if (paused == paused_) return;
    paused_ = paused;
    emit pausedChanged();
    updateTimer();
}

void RobotItem::setManual(bool manual)
{
    if (manual == manual_) return;
    manual_ = manual;
    emit manualChanged();
    updateTimer();
}

void RobotItem::setFallDuration(qreal seconds)
{
    if (qFuzzyCompare(seconds, fallDuration_)) return;
    fallDuration_ = seconds;
    animator_.setFallDuration(float(seconds));
    emit fallDurationChanged();
}

void RobotItem::setAttention(const QPointF& point)
{
    if (point == attention_) return;
    attention_ = point;
    animator_.setAttention(float(point.x()), float(point.y()));
    emit attentionChanged();
}

void RobotItem::setHeading(int heading)
{
    if (heading == heading_) return;
    heading_ = heading;
    animator_.setHeading(float(heading));
    emit headingChanged();
}

bool RobotItem::contains(const QPointF& point) const
{
    if (width() <= 0 || height() <= 0) return false;
    // Inverse of uploadCamera at the plane he stands in.
    const double high = std::max<double>(robot::View::height, robot::View::width * height() / width());
    const double unit = height() / high;
    return animator_.covers(float((point.x() - width() / 2) / unit),
                            float((height() - point.y()) / unit - robot::View::floorMargin));
}

void RobotItem::followWindow(float seconds)
{
    const auto* host = window();
    if (!host || seconds <= 0) return;
    const QPointF position = host->position();
    const double unit = std::max(height() / robot::View::height, 1.0);
    const QPointF moved = hasWindowPosition_ ? (position - windowPosition_) / unit / seconds : QPointF();
    windowPosition_ = position;
    hasWindowPosition_ = true;
    animator_.setBodyVelocity(float(moved.x()));
}

void RobotItem::itemChange(ItemChange change, const ItemChangeData& data)
{
    QQuickRhiItem::itemChange(change, data);
    if (change == ItemVisibleHasChanged) updateTimer();
}

void RobotItem::step(qreal seconds)
{
    animator_.advance(float(seconds));
    update();
}

void RobotItem::tick()
{
    const qreal seconds = elapsed_.nsecsElapsed() / 1e9;
    elapsed_.restart();
    followWindow(float(seconds));
    animator_.advance(float(seconds));
    const double high = std::max<double>(robot::View::height, robot::View::width * height() / std::max(width(), 1.0));
    const double ratio = window() ? window()->effectiveDevicePixelRatio() : 1.0;
    if (redraw_.admit(animator_, float(height() * ratio / high))) update();
    updateTimer();
}

void RobotItem::updateTimer()
{
    if (paused_ || manual_ || !isVisible()) {
        timer_.stop();
        return;
    }
    const int interval = 1000 / animator_.suggestedFrameRate();
    if (timer_.isActive() && timer_.interval() == interval) return;
    if (!timer_.isActive()) {
        elapsed_.restart();
        redraw_.reset();
    }
    timer_.start(interval);
}
