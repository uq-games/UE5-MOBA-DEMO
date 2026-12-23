"""Exercise world-local render targets, relevancy and Slate reconstruction in two client PIE worlds."""
from pathlib import Path
import unreal as u

folder = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())) / "Scripts"
case = "widgets20"
stage = "6"
phase7 = selection = fog = True


def completion(failed):
    u.EditorPythonScripting.set_keep_python_script_alive(False)
    if failed:
        u.log_error("PHASE20 WIDGET LIFECYCLE FAILED")
    else:
        u.log("PHASE20 WIDGET LIFECYCLE PASS")


def widgets20(server, clients, pcs):
    blue, red = heroes(server)
    b, r = pcs["Blue"], pcs["Red"]
    yield .6

    def render_target(world):
        return units(world, cls("FogOfWarActor"))[0].get_editor_property("vision_map")

    def remote(pc, team):
        return next((h for h in units(pc, H) if side(h) == team), None)

    def overhead(hero):
        return hero.get_editor_property("overhead_health_bar_component")

    def current_plate(pc, team, authority):
        replica = remote(pc, team)
        if not replica:
            return False
        component = overhead(replica)
        plate = component.get_user_widget_object() if component else None
        bar = widget(plate, u.ProgressBar, "HealthProgressBar") if plate else None
        if not bar:
            return False
        color = bar.get_editor_property("fill_color_and_opacity")
        return color.r > color.g and near(bar.get_editor_property("percent"), hp(authority) / attr(authority, "MaxHealth"), .005)

    blue_map, red_map = render_target(b), render_target(r)
    check("client canvases are independent and the dedicated server has none",
          blue_map and red_map and blue_map != red_map and not render_target(server))
    towers = units(server, T)
    check("the server removed hero and tower health components",
          towers and not overhead(blue) and not overhead(red) and
          all(not tower.get_editor_property("health_bar") for tower in towers))
    for own, enemy, pc in [(blue, red, b), (red, blue, r)]:
        avatar = pc.get_controlled_pawn()
        bar = overhead(avatar)
        check("owned hero has a live overhead widget " + side(own),
              bar and bar.get_owner() == avatar and bar.is_visible() and bar.get_user_widget_object())
        # Towers remain network relevant. Each world must hide only the opposing health bars at spawn.
        visible = [(tower.get_editor_property("team_tag").export_text(), tower.get_editor_property("health_bar").is_visible())
                   for tower in units(pc, T)]
        check("tower bars follow the local team's sight " + side(own),
              len(visible) == len(towers) and {shown for _, shown in visible} == {True, False} and
              all(shown == (side(own) in team) for team, shown in visible), visible)
        check("own fountain bright and enemy fountain dark " + side(own),
              sample6(pc, pos(own)) > .8 and sample6(pc, pos(enemy)) < .1)
        check("one hero marker at spawn " + side(own), len(markers(pc)) == 1 and len(units(pc, H)) == 1)

    # Before either wave reaches mid, the only moving light at the probe is Blue.
    home = pos(blue)
    probe_point = u.Vector(0, 460, 95)
    before = sample6(b, probe_point)
    goto(blue, 0, 460)
    yield .54
    bright, other = sample6(b, probe_point), sample6(r, probe_point)
    assert blue.teleport(home, u.Rotator())
    yield .55
    after = sample6(b, probe_point)
    check("cleared fog after leaving vision, no cross-world light",
          before < .1 and bright > .8 and other < .1 and after < .1, (before, bright, other, after))
    check("the same two render targets survived repaint", blue_map == render_target(b) and red_map == render_target(r))

    # Rebuild the same HUDs while dragging the minimap. The camera belongs to the old binding.
    for team, pc in pcs.items():
        hud = ui(pc)
        camera = pc.get_component_by_class(cls("CameraControlComponent"))
        point = u.Vector(240, 340, 95)
        uv = chart(pc).world_to_minimap_uv(point, pc.get_controlled_pawn().get_team_tag())
        chart(pc).pan_camera_to_minimap_uv(uv)
        yield .55
        view = pos(pc.get_view_target())
        check("drag targets the same world point " + team,
              camera.get_editor_property("minimap_peeking") and abs(view.x - point.x) < 15 and abs(view.y - point.y) < 15,
              str(view))
        hud.remove_from_parent()
        yield .3
        check("detaching ends minimap peek " + team, not camera.get_editor_property("minimap_peeking"))
        hud.add_to_player_screen()
        yield .35
        check("same player and active markers after reattachment " + team,
              ui(pc) == hud and hud.get_owning_player() == pc and len(markers(pc)) == 1)
        shop = widget(hud, u.Widget, "ShopPanel")
        press_button(pc, "ShopButton")
        yield .12
        check("one click opens the shop " + team, shop.get_visibility() != u.SlateVisibility.COLLAPSED)
        press_button(pc, "ShopButton")
        yield .12
        check("one click closes the shop " + team, shop.get_visibility() == u.SlateVisibility.COLLAPSED)

    def counter(pc, name):
        return int(str(widget(ui(pc), u.TextBlock, name).get_text()).replace(",", ""))

    attack = counter(b, "Stat0")
    cash = gold(b)
    press_button(b, "QuickBuyButton")
    yield .55
    check("reattached quick buy spends once and updates the personal wallet",
          len(bag(b)) == 1 and cash > gold(b) == counter(b, "PersonalGold") == counter(b, "WalletText"))
    check("purchase refreshes displayed attack", counter(b, "Stat0") > attack and
          counter(b, "Stat0") == round(attr(b.get_controlled_pawn(), "AttackDamage")))

    # Move the same remote avatar through three relevancy cycles with different health each time.
    bush = next(v for v in units(server, cls("BushVolume")) if v.get_editor_property("bush_id") == 1)
    center = pos(bush)
    outside = center.y - bush.get_editor_property("region").get_scaled_box_extent().y - 100
    goto(red, center.x + 260, outside)
    for cycle in range(3):
        goto(blue, center.x, center.y)
        yield .6
        check("hidden pawn and marker disappear " + str(cycle),
              tagged(blue, "State.InBush") and not remote(r, "Blue") and len(markers(r)) == 1)
        qa(blue, "Health", attr(blue, "MaxHealth") * (.88 - cycle * .1))
        goto(blue, center.x, outside)
        yield .65
        check("enemy plate reflects the returning pawn " + str(cycle),
              len(markers(r)) == 2 and current_plate(r, "Blue", blue))
        local_bar = widget(ui(b), u.ProgressBar, "HealthBar")
        check("reconstructed local health binding " + str(cycle),
              near(local_bar.get_editor_property("percent"), hp(blue) / attr(blue, "MaxHealth"), .005))

    dmg(red, blue, 50000)
    yield .75
    check("death updates team and personal counters on their own clients",
          blue.is_dead() and counter(r, "PersonalKills") == counter(b, "PersonalDeaths") == 1 and
          counter(b, "RedScore") == counter(r, "RedScore") == 1)
    hud = ui(b)
    hud.remove_from_parent()
    yield .22
    hud.add_to_player_screen()
    yield .42
    shade = widget(hud, u.Widget, "DeathShade")
    check("reconstructed death overlay uses replicated time",
          shade.get_visibility() == u.SlateVisibility.HIT_TEST_INVISIBLE and counter(b, "RespawnCountdown") > 0 and counter(b, "PersonalDeaths") == 1)
    yield from waitfor(lambda: not blue.is_dead(), 14)
    yield .6
    check("respawn clears the overlay and retains the player's inventory",
          not blue.is_dead() and shade.get_visibility() == u.SlateVisibility.COLLAPSED and len(bag(b)) == 1 and
          counter(b, "PersonalGold") == gold(b))


exec((folder / "VerifyMoba.py").read_text(encoding="utf8"))
roster[case] = ("LiuEr", "Hainuo")
