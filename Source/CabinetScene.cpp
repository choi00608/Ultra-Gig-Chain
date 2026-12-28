#include "CabinetScene.h"
#include "GearUI.h"
namespace ugc::ui
{
namespace
{
constexpr float coneRadius = 15.24f;
const juce::Colour amber(0xffffbe59), blue(0xff80d7ee), cream(0xffeeeae2);
juce::String micKey(int mic, const char *suffix)
{
    return "mic" + juce::String(mic) + "_" + suffix;
}
Vec3 cross(Vec3 a, Vec3 b)
{
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
Vec3 unit(Vec3 a)
{
    return a * (1.f / std::max(.0001f, std::sqrt(a.dot(a))));
}
} // namespace
CabinetScene::CabinetScene(UGCProcessor &p, int s, bool small) : processor(p), slot(s), compact(small)
{
    setName("Cabinet 3D scene");
    setOpaque(true);
    setBufferedToImage(true); // Meter repaints reuse the scene until a view or microphone value changes.
    setMouseCursor(juce::MouseCursor::PointingHandCursor);
    setView(0);
    if (compact)
        zoom = 1.25f;
    observed.fill(std::numeric_limits<float>::quiet_NaN());
    startTimerHz(20);
}
CabinetScene::~CabinetScene()
{
    stopTimer();
    endInteraction();
}
float CabinetScene::value(const juce::String &name) const
{
    auto *v = processor.state.getRawParameterValue(id(slot, Kind::cabinet, name));
    return v ? v->load() : 0;
}
bool CabinetScene::active(int mic) const
{
    return value("mic_enabled") > .5f && (mic == 0 || value("mic_count") > .5f);
}
Vec3 CabinetScene::centre(int mic) const
{
    return {value("speakers") > .5f ? (value(micKey(mic, "speaker")) > .5f ? 18.f : -18.f) : 0.f, 30, 0};
}
Vec3 CabinetScene::micPosition(int mic) const
{
    float radius = value(micKey(mic, "position")) * coneRadius;
    float phi = juce::degreesToRadians(value(micKey(mic, "azimuth")));
    return centre(mic) + Vec3{radius * std::cos(phi), radius * std::sin(phi), value(micKey(mic, "distance"))};
}
void CabinetScene::basis(Vec3 &r, Vec3 &u, Vec3 &f) const
{
    float a = juce::degreesToRadians(yaw), b = juce::degreesToRadians(pitch);
    r = {std::cos(a), 0, -std::sin(a)};
    u = {-std::sin(a) * std::sin(b), std::cos(b), -std::cos(a) * std::sin(b)};
    f = {std::sin(a) * std::cos(b), std::sin(b), std::cos(a) * std::cos(b)};
}
float CabinetScene::focal() const
{
    return std::min(getWidth() * 1.6f, getHeight() * 2.5f) * zoom;
}
juce::Point<float> CabinetScene::project(Vec3 point) const
{
    Vec3 r, u, f;
    basis(r, u, f);
    auto d = point - cameraTarget;
    // In FRONT the capsule stays aligned with its point on the grille at every distance.
    const float scale = focal() / (view == 1 ? cameraDistance() : std::max(50.f, cameraDistance() - d.dot(f)));
    return {getWidth() * .5f + d.dot(r) * scale, getHeight() * .5f - d.dot(u) * scale};
}
bool CabinetScene::planePoint(juce::Point<float> point, float z, Vec3 &out) const
{
    if (focal() <= 0)
        return false;
    if (view == 1)
    {
        const auto scale = cameraDistance() / focal();
        out = {cameraTarget.x + (point.x - getWidth() * .5f) * scale,
               cameraTarget.y + (getHeight() * .5f - point.y) * scale, z};
        return true;
    }
    Vec3 r, u, f;
    basis(r, u, f);
    auto eye = cameraTarget + f * cameraDistance();
    auto ray =
        r * ((point.x - getWidth() * .5f) / focal()) + u * ((getHeight() * .5f - point.y) / focal()) - f;
    if (std::abs(ray.z) < .05f)
        return false;
    const float t = (z - eye.z) / ray.z;
    if (t <= 0)
        return false;
    out = eye + ray * t;
    return true;
}
juce::Point<float> CabinetScene::axisHandle(int axis) const
{
    auto w = micPosition(selected);
    auto origin = project(w);
    Vec3 v = axis == 0 ? Vec3{12, 0, 0} : axis == 1 ? Vec3{0, 12, 0} : Vec3{0, 0, 12};
    auto d = project(w + v) - origin;
    if (d.getDistanceFromOrigin() < 8)
        d = {40, 40};
    return origin + d * (60.f / d.getDistanceFromOrigin());
}
juce::Point<float> CabinetScene::angleHandle() const
{
    float a = juce::degreesToRadians(value(micKey(selected, "angle")));
    auto origin = micScreenPosition(selected);
    auto direction = project(micPosition(selected) + Vec3{std::sin(a) * 26, 0, std::cos(a) * 26}) - origin;
    if (direction.getDistanceFromOrigin() < 1)
        direction = {-36, 36};
    auto normal = direction / direction.getDistanceFromOrigin();
    auto handle = origin + normal * std::max(36.f, direction.getDistanceFromOrigin());
    // Keep rotation distinct from translation even when perspective aligns their handles.
    for (int attempt = 0; attempt < 4; ++attempt)
    {
        bool overlaps = false;
        for (int axis = 0; axis < 3; ++axis)
            overlaps = overlaps || handle.getDistanceFrom(axisHandle(axis)) < 22;
        if (!overlaps)
            break;
        handle += juce::Point<float>{-normal.y, normal.x} * 24;
    }
    return handle;
}
void CabinetScene::setView(int preset)
{
    endInteraction();
    view = preset;
    yaw = preset == 1 ? 0.f : preset == 2 ? 68.f : 30.f;
    pitch = preset == 1 ? 0.f : preset == 2 ? 12.f : 20.f;
    mode = preset == 2 ? Tool::distance : Tool::cone;
    frameScene();
    zoom = 1;
    repaint();
}
void CabinetScene::frameScene()
{
    float reach = value("mic0_distance");
    if (value("mic_count") > .5f)
        reach = std::max(reach, value("mic1_distance"));
    cameraDepth = view == 1 ? 222.f : std::max(238.f, 215.f + reach * 1.75f);
    cameraTarget = {0, 28, reach * .5f - 5};
}
void CabinetScene::selectMic(int mic)
{
    endInteraction();
    selected = std::clamp(mic, 0, 1);
    if (onSelection)
        onSelection(selected);
    repaint();
}
void CabinetScene::set(const juce::String &name, float v)
{
    if (auto *p = processor.state.getParameter(id(slot, Kind::cabinet, name)))
        p->setValueNotifyingHost(p->convertTo0to1(v));
}
void CabinetScene::gesture(const juce::String &name)
{
    if (auto *p = processor.state.getParameter(id(slot, Kind::cabinet, name)))
    {
        p->beginChangeGesture();
        gestures.push_back(p);
    }
}
int CabinetScene::coneAt(Vec3 world) const
{
    const bool pair = value("speakers") > .5f;
    const float x = pair ? (world.x < 0 ? -18.f : 18.f) : 0.f;
    return std::hypot(world.x - x, world.y - 30) <= 16.f ? int(x > 0) : -1;
}
void CabinetScene::moveOnCone(Vec3 world, bool allowSwitch)
{
    if (allowSwitch && value("speakers") > .5f)
    {
        const int target = coneAt(world);
        const auto speaker = micKey(selected, "speaker");
        if (target >= 0 && target != (int)value(speaker))
        {
            if (!editingSpeaker)
                gesture(speaker);
            editingSpeaker = true;
            set(speaker, (float)target);
        }
    }
    auto local = world - centre(selected);
    const float radius = std::hypot(local.x, local.y);
    set(micKey(selected, "position"), std::min(1.f, radius / coneRadius));
    if (radius > .0001f)
        set(micKey(selected, "azimuth"), juce::radiansToDegrees(std::atan2(local.y, local.x)));
}
juce::Point<float> CabinetScene::micTag(int mic) const
{
    auto pos = micScreenPosition(mic);
    auto other = micScreenPosition(1 - mic);
    const bool overlap = value("mic_count") > .5f && pos.getDistanceFrom(other) < 52;
    const bool right = pos.x == other.x ? mic == 1 : pos.x > other.x;
    return pos.translated(overlap && right ? 24.f : -24.f, -27.f);
}
void CabinetScene::beginInteraction(juce::Point<float> point, bool orbit)
{
    endInteraction();
    if (compact)
    {
        if (onOpen)
            onOpen();
        return;
    }
    startPoint = point;
    startYaw = yaw;
    startPitch = pitch;
    if (orbit)
    {
        drag = 5;
        return;
    }
    for (int m : {selected, 1 - selected})
        if (active(m) && point.getDistanceFrom(micTag(m)) <= 11)
        {
            selectMic(m);
            return;
        }
    if (active(selected))
    {
        if (point.getDistanceFrom(angleHandle()) < 9)
            drag = 4;
        else
            for (int axis = 0; axis < 3; ++axis)
                if (point.getDistanceFrom(axisHandle(axis)) < 10)
                {
                    drag = axis + 1;
                    break;
                }
    }
    if (drag < 0)
    {
        int nearest = -1;
        float distance = 15;
        // Prefer the selected capsule when the two mics coincide after a copy.
        for (int m : {selected, 1 - selected})
            if (active(m))
            {
                float d = point.getDistanceFrom(micScreenPosition(m));
                if (d < distance && (nearest < 0 || d + 3 < distance))
                {
                    nearest = m;
                    distance = d;
                }
            }
        if (nearest >= 0)
        {
            if (selected != nearest)
                selectMic(nearest);
            drag = mode == Tool::cone ? 0 : mode == Tool::distance ? 3 : 4;
            sideDrag = view == 2 && drag == 3;
        }
        else if (active(selected) && mode == Tool::cone && view != 2 &&
                 planePoint(point, 0, startPlane) && coneAt(startPlane) >= 0)
        {
            drag = 0;
            placing = true;
        }
    }
    if (drag < 0 || !active(selected))
        return;
    startWorld = micPosition(selected);
    startDistance = value(micKey(selected, "distance"));
    startAngle = value(micKey(selected, "angle"));
    if (drag <= 2)
    {
        if (!placing && !planePoint(point, startWorld.z, startPlane))
        {
            drag = -1;
            return;
        }
        gesture(micKey(selected, "position"));
        gesture(micKey(selected, "azimuth"));
        if (placing)
        {
            moveOnCone(startPlane, true);
            repaint();
        }
    }
    else
        gesture(micKey(selected, drag == 3 ? "distance" : "angle"));
}
void CabinetScene::dragInteraction(juce::Point<float> point)
{
    if (drag < 0)
        return;
    auto delta = point - startPoint;
    if (drag == 5)
    {
        view = -1;
        yaw = std::clamp(startYaw + delta.x * .3f, -70.f, 70.f);
        pitch = std::clamp(startPitch + delta.y * .25f, 0.f, 60.f);
    }
    else if (!active(selected))
    {
        endInteraction();
        return;
    }
    else if (drag <= 2)
    {
        Vec3 current;
        if (planePoint(point, placing ? 0 : startWorld.z, current))
        {
            auto world = placing ? current : startWorld + current - startPlane;
            if (drag == 1)
                world.y = startWorld.y;
            if (drag == 2)
                world.x = startWorld.x;
            moveOnCone(world, drag == 0);
        }
    }
    else if (sideDrag)
    {
        // Invert the perspective projection along Z, keeping the capsule under the pointer.
        Vec3 r, u, f;
        basis(r, u, f);
        const auto d = startWorld - cameraTarget;
        const float x = (project(startWorld).x + delta.x - getWidth() * .5f) / focal();
        const float denom = r.z + x * f.z;
        if (std::abs(denom) > .001f)
            set(micKey(selected, "distance"),
                std::clamp(startDistance + (x * (cameraDistance() - d.dot(f)) - d.dot(r)) / denom, 1.f, 200.f));
    }
    else if (drag == 3)
    {
        // Use the initial projection, so the handle cannot accelerate as the mic moves toward the camera.
        auto direction = project(startWorld + Vec3{0, 0, 12}) - project(startWorld);
        if (direction.getDistanceFromOrigin() < 8)
            direction = {40, 40};
        direction /= direction.getDistanceFromOrigin();
        set(micKey(selected, "distance"),
            std::clamp(startDistance + (delta.x * direction.x + delta.y * direction.y) * .5f, 1.f, 200.f));
    }
    else
        set(micKey(selected, "angle"), std::clamp(startAngle + (delta.x - delta.y) * .4f, 0.f, 90.f));
    repaint();
}
void CabinetScene::endInteraction()
{
    for (auto *p : gestures)
        p->endChangeGesture();
    gestures.clear();
    const bool refit = drag == 3;
    drag = -1;
    placing = editingSpeaker = sideDrag = false;
    if (refit)
    {
        frameScene();
        repaint();
    }
}
void CabinetScene::mouseDown(const juce::MouseEvent &e)
{
    beginInteraction(e.position, e.mods.isRightButtonDown() || e.mods.isAltDown());
}
void CabinetScene::mouseDrag(const juce::MouseEvent &e)
{
    dragInteraction(e.position);
}
void CabinetScene::mouseUp(const juce::MouseEvent &)
{
    endInteraction();
}
void CabinetScene::mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &w)
{
    if (drag >= 0)
        return;
    zoom = std::clamp(zoom * std::exp(w.deltaY * .6f), .55f, 2.f);
    repaint();
}
void CabinetScene::timerCallback()
{
    if (processor.kind(slot) != Kind::cabinet)
    {
        endInteraction();
        return;
    }
    bool changed = false;
    const auto &definitions = specs(Kind::cabinet);
    for (size_t i = 0; i < definitions.size() && i < observed.size(); ++i)
    {
        float v = value(definitions[i].key);
        if (observed[i] != v)
        {
            changed = true;
            observed[i] = v;
        }
    }
    if (changed)
    {
        if (drag >= 0 && drag != 5 && !active(selected))
            endInteraction();
        if (drag < 0)
            frameScene();
        repaint();
    }
}
void CabinetScene::paint(juce::Graphics &g)
{
    g.fillAll(juce::Colour(0xff141517));
    struct Face
    {
        std::vector<Vec3> points;
        juce::Colour colour;
        bool filled;
        float width, depth;
        int layer;
    };
    std::vector<Face> faces;
    int layer = 0;
    Vec3 right, up, forward;
    basis(right, up, forward);
    auto add = [&](std::vector<Vec3> points, juce::Colour colour, bool fill = true, float width = 1.f)
    {
        float depth = 0;
        for (auto pt : points)
            depth += cameraDistance() - (pt - cameraTarget).dot(forward);
        depth /= (float)points.size();
        faces.push_back({std::move(points), colour, fill, width, depth, layer});
    };
    auto box = [&](Vec3 a, Vec3 b, juce::Colour c)
    {
        add({{a.x, a.y, b.z}, {b.x, a.y, b.z}, {b.x, b.y, b.z}, {a.x, b.y, b.z}}, c);
        add({{a.x, a.y, a.z}, {a.x, a.y, b.z}, {a.x, b.y, b.z}, {a.x, b.y, a.z}}, c.darker(.35f));
        add({{b.x, a.y, b.z}, {b.x, a.y, a.z}, {b.x, b.y, a.z}, {b.x, b.y, b.z}}, c.darker(.2f));
        add({{a.x, b.y, b.z}, {b.x, b.y, b.z}, {b.x, b.y, a.z}, {a.x, b.y, a.z}}, c.brighter(.15f));
    };
    auto disc = [&](Vec3 centre, float radius, juce::Colour c)
    {
        std::vector<Vec3> points;
        for (int i = 0; i < 40; ++i)
        {
            float a = juce::MathConstants<float>::twoPi * i / 40;
            points.push_back(centre + Vec3{radius * std::cos(a), radius * std::sin(a), 0});
        }
        add(std::move(points), c);
    };
    auto cylinder = [&](Vec3 a, Vec3 b, float radius, juce::Colour c)
    {
        auto axis = unit(b - a);
        auto u = unit(cross(axis, std::abs(axis.y) > .9f ? Vec3{1, 0, 0} : Vec3{0, 1, 0}));
        auto v = cross(axis, u);
        std::vector<Vec3> capA, capB;
        for (int i = 0; i < 12; ++i)
        {
            float theta = juce::MathConstants<float>::twoPi * i / 12,
                  next = juce::MathConstants<float>::twoPi * (i + 1) / 12;
            auto radial = u * std::cos(theta) + v * std::sin(theta),
                 radialNext = u * std::cos(next) + v * std::sin(next);
            add({a + radial * radius, b + radial * radius, b + radialNext * radius, a + radialNext * radius},
                c.withMultipliedBrightness(.7f + .3f * std::abs(std::cos(theta - .5f))));
            capA.push_back(a + radial * radius);
            capB.push_back(b + radial * radius);
        }
        add(std::move(capA), c.brighter(.2f));
        add(std::move(capB), c.darker(.15f));
    };
    for (int z = -30; z <= 220; z += 20)
        add({{-65, 0, (float)z}, {65, 0, (float)z}}, juce::Colour(0xff2a2c2f), false);
    for (int x = -60; x <= 60; x += 20)
        add({{(float)x, 0, -30}, {(float)x, 0, 220}}, juce::Colour(0xff2a2c2f), false);
    bool pair = value("speakers") > .5f;
    float width = pair ? 40.f : 23.f;
    // Separate non-intersecting surfaces before depth sorting: a wide front face's
    // average depth must not cover the farther of two cones when the camera orbits.
    layer = 1;
    box({-width, 1, -28}, {width, 58, 0}, juce::Colour(0xff414143));
    layer = 2;
    box({-width + 2, 3, -1}, {width - 2, 55, .15f}, juce::Colour(0xff1a1b1d));
    layer = 3;
    for (int s = 0; s < (pair ? 2 : 1); ++s)
    {
        Vec3 centre{pair ? (s == 0 ? -18.f : 18.f) : 0, 30, .4f};
        disc(centre, 16, juce::Colour(0xff787674));
        for (int ring = 0; ring < 9; ++ring)
            disc(centre + Vec3{0, 0, .01f * ring}, 15 - ring * 1.15f,
                 juce::Colour(ring % 2 ? 0xff303033 : 0xff414144));
        disc(centre + Vec3{0, 0, .12f}, 4.8f, juce::Colour(0xff19191b));
    }
    layer = 4;
    for (int x = (int)-width + 3; x < width - 2; x += 3)
        add({{(float)x, 4, .7f}, {(float)x, 54, .7f}}, juce::Colour(0xffb9a789).withAlpha(.14f), false, .6f);
    for (int y = 5; y < 55; y += 3)
        add({{-width + 3, (float)y, .7f}, {width - 3, (float)y, .7f}},
            juce::Colour(0xffb9a789).withAlpha(.14f), false, .6f);
    layer = 5;
    box({-9, 58, -18}, {9, 60, -12}, juce::Colour(0xff182025));
    int count = 1 + (int)value("mic_count");
    for (int m = 0; m < count; ++m)
    {
        auto w = micPosition(m);
        float a = juce::degreesToRadians(value(micKey(m, "angle")));
        Vec3 direction{std::sin(a), 0, std::cos(a)};
        auto colour = (m == 0 ? amber : blue);
        if (!active(m))
            colour = colour.darker(.65f);
        layer = selected == m ? 7 : 6;
        auto bottom = w + direction * 15;
        cylinder({bottom.x, 1, bottom.z}, {bottom.x, bottom.y - 1, bottom.z}, .5f, juce::Colour(0xff72818a));
        for (int n = 0; n < 3; ++n)
        {
            float t = n * juce::MathConstants<float>::twoPi / 3;
            cylinder({bottom.x, 1, bottom.z}, {bottom.x + 8 * std::cos(t), .7f, bottom.z + 8 * std::sin(t)},
                     .45f, juce::Colour(0xff65727a));
        }
        const int type = (int)value(micKey(m, "type"));
        cylinder(w + direction * 3, bottom, type >= 2 ? 2.4f : 1.5f, colour.darker(.35f));
        cylinder(w, w + direction * 4, type >= 2 ? 2.8f : 2.f, colour);
        for (int i = 1; i < 4; ++i)
            cylinder(w + direction * (float)i, w + direction * (i + .16f), type >= 2 ? 2.88f : 2.08f,
                     juce::Colour(0xff2d3b3f));
        layer = 5;
        add({centre(m), {w.x, w.y, 0}, w}, colour.withAlpha(.5f), false, 1);
    }
    std::stable_sort(faces.begin(), faces.end(), [](const auto &a, const auto &b)
                     { return a.layer == b.layer ? a.depth > b.depth : a.layer < b.layer; });
    for (const auto &face : faces)
    {
        juce::Path path;
        auto first = project(face.points.front());
        path.startNewSubPath(first);
        for (size_t i = 1; i < face.points.size(); ++i)
            path.lineTo(project(face.points[i]));
        g.setColour(face.colour);
        if (face.filled)
        {
            path.closeSubPath();
            g.fillPath(path);
        }
        else
            g.strokePath(path, juce::PathStrokeType(face.width));
    }
    for (int m = 0; m < count; ++m)
    {
        auto pos = micScreenPosition(m);
        auto colour = m == 0 ? amber : blue;
        if (!active(m))
            colour = colour.withAlpha(.5f);
        g.setColour(colour);
        if (!compact && active(m))
        {
            auto w = micPosition(m);
            auto target = project({w.x, w.y, 0});
            g.drawEllipse(target.x - 4, target.y - 4, 8, 8, 1.5f);
        }
        if (m == selected && !compact && active(m))
            g.drawEllipse(pos.x - 13, pos.y - 13, 26, 26, 2.f);
        auto tag = micTag(m);
        g.fillEllipse(tag.x - 10, tag.y - 10, 20, 20);
        g.setColour(juce::Colour(0xff141517));
        g.setFont(juce::FontOptions(13, juce::Font::bold));
        g.drawText(m == 0 ? "A" : "B", juce::Rectangle<float>(tag.x - 10, tag.y - 10, 20, 20),
                   juce::Justification::centred);
    }
    if (!compact && active(selected))
    {
        auto origin = micScreenPosition(selected);
        const juce::Colour colours[] = {juce::Colour(0xffe87a73), juce::Colour(0xff95cc85),
                                        juce::Colour(0xff79bafb)};
        for (int axis = 0; axis < 3; ++axis)
        {
            auto end = axisHandle(axis);
            g.setColour(colours[axis]);
            g.drawLine({origin, end}, 1.6f);
            g.fillEllipse(end.x - 5, end.y - 5, 10, 10);
            g.setFont(juce::FontOptions(11, juce::Font::bold));
            g.drawText(
                axis == 0   ? "X"
                : axis == 1 ? "Y"
                            : "Z / cm",
                juce::Rectangle<float>(end.x + (axis == 2 ? -30 : 7), end.y + (axis == 2 ? 8 : -10), 48, 18),
                juce::Justification::centredLeft);
        }
        juce::Path arc;
        for (int i = 0; i <= 24; ++i)
        {
            float a = juce::MathConstants<float>::halfPi * i / 24;
            auto pt = project(micPosition(selected) + Vec3{std::sin(a) * 26, 0, std::cos(a) * 26});
            if (i == 0)
                arc.startNewSubPath(pt);
            else
                arc.lineTo(pt);
        }
        g.setColour((selected == 0 ? amber : blue).withAlpha(.65f));
        g.strokePath(arc, juce::PathStrokeType(1));
        auto handle = angleHandle();
        float incidence = juce::degreesToRadians(value(micKey(selected, "angle")));
        auto anchor =
            project(micPosition(selected) + Vec3{std::sin(incidence) * 26, 0, std::cos(incidence) * 26});
        g.drawLine({anchor, handle}, 1);
        g.setColour(selected == 0 ? amber : blue);
        g.drawEllipse(handle.x - 6, handle.y - 6, 12, 12, 2);
    }
    g.setColour(cream);
    g.setFont(juce::FontOptions(compact ? 11 : 13, juce::Font::bold));
    const auto status = !active(0) ? "   /   PICKUP OFF" : count == 2 ? "   /   2 MICS" : "   /   1 MIC";
    g.drawText(juce::String(pair ? "2 x 12" : "1 x 12") + status,
               getLocalBounds().reduced(12).withHeight(22), juce::Justification::topLeft);
    g.setFont(juce::FontOptions(12));
    g.setColour(juce::Colour(0xffbcbdbf));
    if (!compact)
        g.drawText("Right-drag to orbit   /   Scroll to zoom", getLocalBounds().reduced(12).withHeight(20),
                   juce::Justification::topRight);
    g.drawText(compact ? "CLICK TO POSITION MICROPHONES"
               : !active(selected) ? "Enable pickup to position the microphones"
               : mode == Tool::angle ? "Drag the capsule right or up to increase the off-axis angle"
               : mode == Tool::distance ? "Drag the capsule along Z to adjust distance"
               : view == 2 ? "Drag the capsule across the cone"
                           : "Click a speaker to place the selected mic or drag its capsule",
               getLocalBounds().reduced(12).withTop(getHeight() - 30), juce::Justification::centredLeft);
}
CabinetMicEditor::CabinetMicEditor(UGCProcessor &p, int s) : scene(p, s), processor(p), slot(s)
{
    setName("3D microphone editor");
    setSize(1020, 600);
    panelTheme.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff35373a));
    panelTheme.setColour(juce::TextButton::buttonOnColourId, amber);
    panelTheme.setColour(juce::TextButton::textColourOnId, juce::Colour(0xff161718));
    panelTheme.setColour(juce::ComboBox::backgroundColourId, juce::Colour(0xff191a1c));
    panelTheme.setColour(juce::Slider::backgroundColourId, juce::Colour(0xff55575a));
    panelTheme.setColour(juce::Slider::textBoxOutlineColourId, juce::Colour(0xff55575a));
    panelTheme.setColour(juce::ToggleButton::tickColourId, amber);
    setLookAndFeel(&panelTheme);
    title.setText("CABINET  /  MIC PLACEMENT", juce::dontSendNotification);
    title.setFont(juce::FontOptions(19, juce::Font::bold));
    hint.setFont(juce::FontOptions(13));
    for (auto *c : std::initializer_list<juce::Component *>{
             &scene, &title, &hint, &typeLabel, &speakerLabel, &micA, &micB, &cone, &distance, &angle,
             &stage, &front, &side, &pickup, &dual, &type, &speaker, &response, &speakers, &invert, &copy, &reset})
        addAndMakeVisible(*c);
    micB.setColour(juce::TextButton::buttonOnColourId, blue);
    typeLabel.setText("Microphone", juce::dontSendNotification);
    speakerLabel.setText("Target / view only", juce::dontSendNotification);
    for (auto *label : {&typeLabel, &speakerLabel})
    {
        label->setFont(juce::FontOptions(13));
        label->setColour(juce::Label::textColourId, juce::Colour(0xffc4c2bb));
    }
    type.addItemList(cabinetMicNames(), 1);
    type.setName("Microphone model");
    response.setName("Microphone response");
    response.addItemList({"Legacy response", "Reference response"}, 1);
    response.setTooltip("Shared by both microphones. Reference uses model-specific proximity and off-axis colour.");
    speakers.setName("Cabinet speakers");
    speakers.addItemList({"1 x 12", "2 x 12"}, 1);
    speaker.setName("Target speaker");
    speaker.addItemList({"Speaker 1", "Speaker 2"}, 1);
    speaker.setTooltip("Both speakers share one tone. Target and azimuth only change the placement on screen.");
    responseAttachment = std::make_unique<ComboAttachment>(p.state, id(s, Kind::cabinet, "mic_response"), response);
    speakersAttachment = std::make_unique<ComboAttachment>(p.state, id(s, Kind::cabinet, "speakers"), speakers);
    pickupAttachment = std::make_unique<ButtonAttachment>(p.state, id(s, Kind::cabinet, "mic_enabled"), pickup);
    dualAttachment = std::make_unique<ButtonAttachment>(p.state, id(s, Kind::cabinet, "mic_count"), dual);
    dual.onClick = pickup.onClick = [this] { timerCallback(); };
    micA.onClick = [this] { activate(0); };
    micB.onClick = [this] { activate(1); };
    scene.onSelection = [this](int m) { select(m); };
    copy.onClick = [this] { editMic(true); };
    reset.onClick = [this] { editMic(false); };
    copy.setTooltip("Overwrite the other mic with this mic's settings and enable both mics.");
    reset.setTooltip("Restore only the selected microphone to its defaults.");
    cone.onClick = [this] { scene.setTool(CabinetScene::Tool::cone); refreshTools(); };
    distance.onClick = [this] { scene.setTool(CabinetScene::Tool::distance); refreshTools(); };
    angle.onClick = [this] { scene.setTool(CabinetScene::Tool::angle); refreshTools(); };
    stage.onClick = [this] { setView(0); };
    front.onClick = [this] { setView(1); };
    side.onClick = [this] { setView(2); };
    setView(0);
    const char *names[] = {"Distance / cm", "Centre to edge", "Off-axis / deg", "Azimuth / view only",
                           "Level / dB", "Pan / L to R", "Proximity / x", "Off-axis colour / x"};
    for (int i = 0; i < controls; ++i)
    {
        labels[i].setText(names[i], juce::dontSendNotification);
        labels[i].setFont(juce::FontOptions(13.5f));
        addAndMakeVisible(labels[i]);
        sliders[i].setName(names[i]);
        sliders[i].setSliderStyle(juce::Slider::LinearHorizontal);
        sliders[i].setTextBoxStyle(juce::Slider::TextBoxRight, false, 68, 25);
        sliders[i].setScrollWheelEnabled(false);
        addAndMakeVisible(sliders[i]);
    }
    sliders[3].setTooltip("Degrees around the cone. Direction is visual only.");
    select(0);
    startTimerHz(20);
}
CabinetMicEditor::~CabinetMicEditor()
{
    stopTimer();
    setLookAndFeel(nullptr);
}
float CabinetMicEditor::value(const juce::String &name) const
{
    return processor.state.getRawParameterValue(id(slot, Kind::cabinet, name))->load();
}
void CabinetMicEditor::refreshTools()
{
    const auto tool = scene.currentTool();
    cone.setToggleState(tool == CabinetScene::Tool::cone, juce::dontSendNotification);
    distance.setToggleState(tool == CabinetScene::Tool::distance, juce::dontSendNotification);
    angle.setToggleState(tool == CabinetScene::Tool::angle, juce::dontSendNotification);
    const int v = scene.currentView();
    stage.setToggleState(v == 0, juce::dontSendNotification);
    front.setToggleState(v == 1, juce::dontSendNotification);
    side.setToggleState(v == 2, juce::dontSendNotification);
}
void CabinetMicEditor::setView(int v)
{
    scene.setView(v);
    refreshTools();
}
void CabinetMicEditor::activate(int m)
{
    // Selecting a badge or changing views must never enable capture.
    if (m == 1 && value("mic_count") < .5f)
        processor.setValue(id(slot, Kind::cabinet, "mic_count"), 1);
    if (value("mic_enabled") < .5f)
        processor.setValue(id(slot, Kind::cabinet, "mic_enabled"), 1);
    scene.selectMic(m);
}
void CabinetMicEditor::editMic(bool copyToOther)
{
    scene.endInteraction();
    const auto prefix = micKey(selected, "");
    for (const auto &spec : specs(Kind::cabinet))
        if (spec.key.startsWith(prefix))
        {
            const auto dest = copyToOther ? micKey(1 - selected, "") + spec.key.substring(prefix.length()) : spec.key;
            const float next = copyToOther ? value(spec.key) : spec.def;
            if (value(dest) != next)
                processor.setValue(id(slot, Kind::cabinet, dest), next);
        }
    if (copyToOther && value("mic_count") < .5f)
        processor.setValue(id(slot, Kind::cabinet, "mic_count"), 1);
    timerCallback();
}
void CabinetMicEditor::select(int m)
{
    selected = m;
    typeAttachment.reset();
    speakerAttachment.reset();
    invertAttachment.reset();
    for (auto &a : attachments)
        a.reset();
    const auto param = [&](const char *suffix) { return id(slot, Kind::cabinet, micKey(m, suffix)); };
    typeAttachment = std::make_unique<ComboAttachment>(processor.state, param("type"), type);
    speakerAttachment = std::make_unique<ComboAttachment>(processor.state, param("speaker"), speaker);
    invertAttachment = std::make_unique<ButtonAttachment>(processor.state, param("polarity"), invert);
    const char *keys[] = {"distance", "position", "angle", "azimuth", "level", "pan", "proximity", "offaxis"};
    const auto colour = m == 0 ? amber : blue;
    hint.setColour(juce::Label::textColourId, colour);
    for (int i = 0; i < controls; ++i)
    {
        sliders[i].setComponentID(keys[i]);
        sliders[i].setColour(juce::Slider::trackColourId, colour);
        sliders[i].setColour(juce::Slider::thumbColourId, colour);
        sliders[i].setColour(juce::Slider::textBoxTextColourId, colour);
        attachments[i] = std::make_unique<SliderAttachment>(processor.state, param(keys[i]), sliders[i]);
    }
    copy.setButtonText(m == 0 ? "Copy A to B" : "Copy B to A");
    reset.setButtonText(m == 0 ? "Reset A" : "Reset B");
    timerCallback();
}
void CabinetMicEditor::timerCallback()
{
    refreshTools();
    const bool enabled = value("mic_enabled") > .5f;
    const bool two = value("mic_count") > .5f;
    const bool reference = value("mic_response") > .5f;
    if (!two && selected == 1)
    {
        scene.selectMic(0);
        return;
    }
    micA.setButtonText(enabled ? "MIC A" : "+ MIC A");
    micB.setButtonText(enabled && two ? "MIC B" : "+ MIC B");
    micA.setToggleState(enabled && selected == 0, juce::dontSendNotification);
    micB.setToggleState(enabled && selected == 1, juce::dontSendNotification);
    type.setEnabled(enabled);
    const bool pair = value("speakers") > .5f;
    speaker.setEnabled(enabled && pair);
    speaker.setVisible(pair);
    speakerLabel.setVisible(pair);
    type.setBounds(628, 151, pair ? 206 : 362, 31);
    invert.setEnabled(enabled);
    copy.setEnabled(enabled);
    reset.setEnabled(enabled);
    for (int i = 0; i < controls; ++i)
    {
        sliders[i].setEnabled(enabled && (i < 6 || reference));
        labels[i].setAlpha(sliders[i].isEnabled() ? 1.f : .45f);
    }
    const int model = std::clamp((int)value(micKey(selected, "type")), 0, 3);
    const auto voice = cabinetMicNames()[model] + "   /   " + cabinetMicCharacter(model);
    type.setTooltip(voice);

    hint.setText(!enabled ? "Pickup is off. Select + MIC A or + MIC B to start."
                         : !reference ? "Legacy response   /   Proximity and off-axis colour require Reference."
                                      : voice, juce::dontSendNotification);
}
void CabinetMicEditor::paint(juce::Graphics &g)
{
    g.fillAll(juce::Colour(0xff1b1c1e));
    g.setColour(juce::Colour(0xff26272a));
    g.fillRoundedRectangle(610, 68, 398, 520, 9);
    g.setColour(juce::Colour(0xff444548));
    for (auto y : {56, 198, 345, 525})
        g.drawHorizontalLine(y, y == 56 ? 12.f : 628.f, y == 56 ? 1008.f : 990.f);
}
void CabinetMicEditor::resized()
{
    title.setBounds(12, 12, 355, 30);
    speakers.setBounds(465, 12, 100, 30);
    response.setBounds(577, 12, 185, 30);
    pickup.setBounds(786, 12, 104, 30);
    dual.setBounds(904, 12, 100, 30);
    cone.setBounds(12, 70, 78, 30);
    distance.setBounds(96, 70, 97, 30);
    angle.setBounds(199, 70, 78, 30);
    stage.setBounds(378, 70, 60, 30);
    front.setBounds(444, 70, 75, 30);
    side.setBounds(525, 70, 72, 30);
    scene.setBounds(12, 112, 585, 438);
    hint.setBounds(12, 554, 585, 31);
    micA.setBounds(628, 83, 177, 34);
    micB.setBounds(813, 83, 177, 34);
    typeLabel.setBounds(624, 127, 198, 20);

    speakerLabel.setBounds(842, 127, 150, 20);
    speaker.setBounds(846, 151, 144, 31);
    for (int i = 0; i < controls; ++i)
    {
        int y = 203 + i * 33 + (i >= 4 ? 16 : 0);
        labels[i].setBounds(624, y, 138, 30);
        sliders[i].setBounds(762, y, 228, 30);
    }
    invert.setBounds(624, 488, 165, 30);
    copy.setBounds(628, 537, 177, 34);
    reset.setBounds(813, 537, 177, 34);
}
} // namespace ugc::ui
