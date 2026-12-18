"""Lifetime regression for the owner-only link between an anchor Cue and a moving avatar."""

from pathlib import Path
import shutil, struct, time, traceback
import unreal as u


def guide20(server, clients, pcs):
    x, z, b, r = yield from show9(server, clients, pcs, 270, 1780)
    for world in (server, *clients):
        G.set_global_time_dilation(world, 1.0)
    yield from resize12(r)
    zoom(r, 1780)
    user = b.get_controlled_pawn()
    anchor = cls("HainuoAnchor")

    def guides(world, visible=False):
        return [
            c
            for a in units(world, cls("SkillIndicator"))
            if a.actor_has_tag("AnchorGuide")
            for c in a.get_components_by_class(u.StaticMeshComponent)
            if c.get_name() == "AimShape" and (not visible or c.is_visible())
        ]

    def cores(world):
        return [
            c
            for a in units(world, sigil)
            for c in a.get_components_by_class(u.MaterialBillboardComponent)
            if "AnchorCore" in map(str, prop(c, "component_tags"))
        ]

    def detached():
        return (
            not prop(x, "anchor")
            and not prop(user, "anchor")
            and not prop(chart(b), "has_local_anchor")
            and not any(units(w, anchor) or guides(w) or cores(w) for w in (server, b, r))
        )

    def error():
        (shape,) = guides(b, True)
        direction = pos(prop(user, "anchor")) - pos(user)
        delta = shape.get_world_location() - pos(user)
        return norm11(delta - direction * (141 / norm11(direction)))

    check("no stale guide in a new match", detached())
    for i in range(3):
        label = "anchor cycle " + str(i + 1) + " "
        isolate_duel(server)
        if i:
            yield from clear(x, "W")
            yield from clear(x, "E")
        goto(x, -135, 425)
        goto(z, 135, 425)
        yield 0.45
        start = pos(x)
        yield from cast(b, "W", z, 0.01)
        errors = []
        until = now(server) + 0.85
        while now(server) < until:
            if guides(b, True):
                errors.append(error())
            assert not guides(server) and not guides(r)
            yield 0
        check(
            label + "one live guide fixed to local root",
            len(errors) >= 3
            and max(errors) < 0.2
            and len(guides(b)) == 1
            and len(cores(b)) == 1
            and cores(b)[0].is_visible(),
            (len(errors), max(errors, default=-1)),
        )
        owner = guides(b)[0].get_owner()
        check(
            label + "owner marker only, despite enemy line of sight",
            len(units(r, anchor)) == 1
            and not prop(heroes(r)[0], "anchor")
            and not prop(chart(r), "has_local_anchor")
            and prop(chart(b), "has_local_anchor")
            and not prop(owner, "replicates")
            and norm11(pos(prop(user, "anchor")) - start) < 15,
        )
        server19(server, label + "active")
        if i == 0:
            capture(b, "P20_Anchor_Owner")
            capture(r, "P20_Anchor_Rival")
            yield 0.12
        for dx, dy, visible in [(0, -178, False), (-310, -260, True), (-182, 0, False), (-280, 85, True)]:
            goto(x, start.x + dx, start.y + dy)
            yield from waitfor(lambda: norm11(pos(x) - pos(user)) < 6)
            yield 0.14
            check(
                label + "inside radius" if not visible else label + "redirect on reentry",
                norm11(pos(x) - pos(user)) < 6
                and (norm11(pos(user) - start) > 220) == visible
                and len(guides(b)) == 1
                and guides(b)[0].get_owner() == owner
                and bool(guides(b, True)) == visible
                and (not visible or error() < 0.2)
                and not guides(r)
                and not guides(server),
                (dx, dy, visible, len(guides(b, True))),
            )
            if i == 0 and dx == 0:
                capture(b, "P20_Anchor_Inside")
            if i == 0 and dx == -310:
                capture(b, "P20_Anchor_Return")
        if i < 2:
            yield from cast(b, "E", z, 0.35)
            check(
                label + "active during domain", tagged(x, "State.Ability.HainuoDomain") and len(guides(b)) == 1
            )
        else:
            dmg(z, x, 50000)
            check(label + "owner killed", x.is_dead())
        yield from waitfor(detached, 3.6)
        yield 0.21
        check(
            label + "guide core marker and map clear",
            detached() and (x.is_dead() if i == 2 else all(norm11(pos(t) - start) < 45 for t in (x, user))),
        )
        server19(server, label + "retired")
        if i == 0:
            capture(b, "P20_Anchor_After")
    u.log("P20 guide exit paths rewind=2 death=1")


if globals().get("case") != "guide20":
    folder = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())) / "Scripts"
    exec((folder / "MobaEvidence.py").read_text(encoding="utf8"))
    out = evidence_dir(folder, 20) / "Guide"
    cases = {"guide20": ("Hainuo", "LiuEr")}
    extra_scenes = ["Test12Scenes", "Test13Scenes", "Monitor19", "Test20CueLife"]

    def verify_frames(requested):
        assert set(requested) == {"P20_Anchor_" + key for key in ("Owner", "Rival", "Inside", "Return", "After")}
        u.log("PHASE20 GUIDE PASS 3/3")

    exec((folder / "MobaGallery.py").read_text(encoding="utf8"))
