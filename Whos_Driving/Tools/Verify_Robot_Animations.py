"""Run with UnrealEditor-Cmd -run=pythonscript on a temporary editor world."""

import math
import unreal as ue


def Spawn(actors, path, location):
    blueprint = ue.load_asset(path)
    return actors.spawn_actor_from_class(blueprint.generated_class(), location, ue.Rotator(), True)


def Evaluate(character, mesh):
    # Changing component properties in the editor can reconstruct Blueprint children.
    components = character.get_components_by_class(ue.SkeletalMeshComponent)
    body = next(part for part in components if part.skeletal_mesh_asset == mesh)
    animationClass = ue.GRobotAnimInstance.static_class()
    assert body.get_editor_property("anim_class") == animationClass
    combat = character.get_component_by_class(ue.GVehicleCombatComponent)
    view = next(part for part in components if part.get_name().startswith("GothFirstPerson"))
    if view.get_editor_property("leader_pose_component") != body:
        assert combat.configure_robot_view()
    body.set_anim_instance_class(None)
    body.set_anim_instance_class(animationClass)
    assert body.get_anim_instance()
    owner = view
    assert owner.skeletal_mesh_asset.get_name() == "SKM_RobotFirstPerson"
    assert owner.get_editor_property("leader_pose_component") == body
    assert owner.get_editor_property("only_owner_see") and owner.get_editor_property("visible")
    assert owner.get_editor_property("render_in_main_pass") and not owner.get_editor_property("hidden_in_game")
    assert body.get_editor_property("owner_no_see")
    assert owner.skeletal_mesh_asset.skeleton == mesh.skeleton
    for bone in ("hand_l", "hand_r", "pelvis", "spine_03"):
        world = ue.RelativeTransformSpace.RTS_WORLD
        assert math.dist(Position(owner, bone, world), Position(body, bone, world)) < 0.1, bone
    camera = character.get_component_by_class(ue.CameraComponent)
    eye = camera.get_world_location()
    position = (eye.x, eye.y, eye.z)
    head = Position(body, "head", ue.RelativeTransformSpace.RTS_WORLD)
    chest = Position(body, "spine_03", ue.RelativeTransformSpace.RTS_WORLD)
    assert math.dist(position, chest) > 32, (position, chest)
    assert position[2] > head[2], (position, head)
    assert math.dist(position, head) < 16, (position, head)
    return body


def Position(body, bone, space=ue.RelativeTransformSpace.RTS_COMPONENT):
    point = body.get_socket_transform(bone, space).translation
    return (point.x, point.y, point.z)


def SetWindow(combat, alpha):
    state = ue.GVehicleWindowState()
    state.set_editor_property("outside", alpha > 0)
    state.set_editor_property("start_alpha", alpha)
    state.set_editor_property("start_time", combat.get_server_time())
    combat.set_editor_property("window_state", state)


def CheckWindow(character, mesh, combat, index):
    SetWindow(combat, 0.0)
    body = Evaluate(character, mesh)
    rest = Position(body, "pelvis", ue.RelativeTransformSpace.RTS_WORLD)
    assert abs(Position(body, "head")[0]) < 5
    SetWindow(combat, 0.5)
    midway = Position(Evaluate(character, mesh), "head")
    assert 10 < abs(midway[0]) < 80
    SetWindow(combat, 1.0)
    body = Evaluate(character, mesh)
    side = 1 if index % 2 == 0 else -1
    assert Position(body, "head")[0] * side > 80
    tip = Position(body, "waist_tip")
    wrist = Position(body, "hand_r")
    # Keep world aim fixed and turn the test actor to vary the relative heading.
    for yaw in range(45, 361, 45):
        character.set_actor_relative_rotation(ue.Rotator(yaw=yaw), False, True)
        body = Evaluate(character, mesh)
        assert math.dist(tip, Position(body, "waist_tip")) < 0.05
        travel = math.dist(wrist, Position(body, "hand_r"))
        if yaw == 180:
            assert travel > 20, travel
        if yaw == 360:
            assert travel < 0.1, travel
    character.set_actor_relative_rotation(ue.Rotator(), False, True)
    SetWindow(combat, 0.0)
    return rest


def CheckCabin(car, character):
    mesh = ue.load_asset("/Game/Assets/Characters/Robot/Meshes/SKM_Robot")
    seating = car.get_component_by_class(ue.GVehicleSeatingComponent)
    combat = character.get_component_by_class(ue.GVehicleCombatComponent)
    player = ue.get_default_object(ue.PlayerState)
    snap = ue.AttachmentRule.SNAP_TO_TARGET
    seats = {}
    arrivals = {}
    for source in range(4):
        seat = seating.get_seat_component(source)
        character.attach_to_component(seat, "None", snap, snap, ue.AttachmentRule.KEEP_WORLD, False)
        character.set_actor_relative_transform(seat.get_editor_property("character_offset"), False, True)
        states = [ue.GVehicleSeatState() for _ in range(4)]
        states[source].set_editor_property("occupant", character)
        states[source].set_editor_property("player_state", player)
        seating.set_editor_property("seat_states", states)
        assert combat.get_seat_index() == source
        seats[source] = CheckWindow(character, mesh, combat, source)
        if source == 0:
            CheckDriving(character, mesh, combat)
        now = combat.get_server_time()
        for target in range(4):
            if target == source:
                continue
            points = []
            turns = []
            for step in range(1, 21):
                progress = step / 20.0
                state = states[target]
                state.set_editor_property("reserved_by", player)
                state.set_editor_property("transition_start_time", now - progress)
                state.set_editor_property("transition_end_time", now + 1.0 - progress)
                seating.set_editor_property("seat_states", states)
                body = Evaluate(character, mesh)
                camera = character.get_component_by_class(ue.CameraComponent)
                turns.append(camera.get_editor_property("relative_rotation").pitch)
                points.append(Position(body, "pelvis", ue.RelativeTransformSpace.RTS_WORLD))
            assert min(turns) < -4 and abs(turns[-1]) < 0.01, turns
            assert math.dist(points[9], seats[source]) > 10
            assert math.dist(points[9], points[-1]) > 10
            arrivals[source, target] = points[-1]
            states[target] = ue.GVehicleSeatState()
    errors = [math.dist(point, seats[target]) for (_, target), point in arrivals.items()]
    ue.log(f"RESULT {len(errors)} transfers, 4 windows, maximum arrival error {max(errors):.3f} cm")
    assert len(errors) == 12 and max(errors) < 1.0


def CheckDriving(character, mesh, combat):
    clips = combat.get_editor_property("robot_animations")
    for key in ("drive_steer", "drive_throttle", "drive_brake", "drive_look_yaw", "drive_look_pitch"):
        clip = clips.get_editor_property(key)
        assert clip and clip.get_editor_property("skeleton") == mesh.skeleton, key

    # Keep the aim fixed in world space. Vary both angles relative to the driver's seat.
    grip = clips.get_editor_property("driver_grip")
    wheel = Position(Evaluate(character, mesh), "hand_r")
    errors = []
    for yaw, roll in [(0, 0), (-92, 0), (112, 0), (-89, 10), (-56, -10), (56, 10), (98, -10)]:
        character.set_actor_relative_rotation(ue.Rotator(yaw=yaw, roll=roll), False, True)
        body = Evaluate(character, mesh)
        wrist = body.get_socket_transform("hand_l", ue.RelativeTransformSpace.RTS_WORLD)
        forward = ue.MathLibrary.get_right_vector((wrist.rotation * grip.rotation).rotator())
        errors.append(math.degrees(math.acos(min(1.0, forward.x))))
        assert math.dist(wheel, Position(body, "hand_r")) < 0.1
    character.set_actor_relative_rotation(ue.Rotator(), False, True)
    assert max(errors) < 0.1, errors

    actors = ue.get_editor_subsystem(ue.EditorActorSubsystem)
    weapon = actors.spawn_actor_from_class(ue.GVehicleWeapon, ue.Vector(0, 0, 1200), ue.Rotator(), True)
    try:
        pistol = ue.load_asset("/Game/Assets/M8Shooter/Weapons/DA_GM8Pistol")
        weapon.set_editor_property("definition", pistol)
        # A temporary editor actor does not run BeginPlay/ConfigureMeshes.
        for part in weapon.get_components_by_class(ue.SkeletalMeshComponent):
            part.set_skeletal_mesh_asset(pistol.get_editor_property("mesh"))
        combat.set_editor_property("weapons", [weapon])
        combat.set_editor_property("selected_weapon_index", 0)
        now = combat.get_server_time()
        weapon.set_editor_property("action_start_time", now - 0.5)
        weapon.set_editor_property("reload_end_time", now + 0.5)
        hands = []
        for reloading in (False, True, False):
            weapon.set_editor_property("reloading", reloading)
            body = Evaluate(character, mesh)
            hands.append(Position(body, "hand_l"))
            assert math.dist(wheel, Position(body, "hand_r")) < 0.1
        assert math.dist(hands[0], hands[1]) > 5 and math.dist(hands[0], hands[2]) < 0.1, hands
        ue.log(f"RESULT Driver reload passed, maximum sight error {max(errors):.4f} degrees")
    finally:
        combat.set_editor_property("selected_weapon_index", -1)
        combat.set_editor_property("weapons", [])
        actors.destroy_actor(weapon)


def CheckWeaponTracks():
    for name in ("Pistol", "Rifle"):
        weapon = ue.load_asset("/Game/Assets/M8Shooter/Weapons/DA_GM8" + name)
        mesh = weapon.get_editor_property("mesh")
        component = ue.SkeletalMeshComponent()
        component.set_skeletal_mesh_asset(mesh)
        sockets = [item.get_editor_property("socket") for item in weapon.get_editor_property("attachments")]
        assert "OpticSocket" in map(str, sockets) and component.does_socket_exist("OpticSocket"), name
        for key in ("weapon_fire", "weapon_reload", "weapon_empty_reload"):
            clip = weapon.get_editor_property(key)
            assert clip and clip.get_editor_property("skeleton") == mesh.skeleton, key
            bone = "Slider" if key == "weapon_fire" else "Mag"
            points = []
            for step in range(21):
                time = step * clip.get_play_length() / 20
                pose = ue.AnimPoseExtensions.get_anim_pose_at_time(clip, time, ue.AnimPoseEvaluationOptions())
                points.append(ue.AnimPoseExtensions.get_bone_pose(pose, bone, ue.AnimPoseSpaces.WORLD).translation)
            assert max(p.distance(points[0]) for p in points) > 0.01, (name, key, bone)
        ue.log(f"RESULT {name} optic socket, shot and reload tracks passed")


def Run():
    CheckWeaponTracks()
    actors = ue.get_editor_subsystem(ue.EditorActorSubsystem)
    car = Spawn(actors, "/Game/Blueprints/Vehicle/BP_GPlayerCar", ue.Vector(0, 0, 1000))
    character = Spawn(actors, "/Game/Blueprints/PlayerCharacter/BP_GFirstPersonCharacter", ue.Vector(400, 0, 1000))
    try:
        CheckCabin(car, character)
    finally:
        actors.destroy_actor(character)
        actors.destroy_actor(car)


if __name__ == "__main__":
    Run()
