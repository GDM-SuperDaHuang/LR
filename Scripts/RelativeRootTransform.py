import unreal


# ============================================================
# 配置
# ============================================================

# 从脚本打印的列表中确认两个 Rig 的索引
ATTACKER_RIG_INDEX = 0
VICTIM_RIG_INDEX = 1

# 如果一个角色只有一个 SkeletalMeshComponent，可以保持 None。
# 如果存在多个 SkeletalMeshComponent，则填写主身体 Mesh 的组件名称。
ATTACKER_MESH_COMPONENT_NAME = None
VICTIM_MESH_COMPONENT_NAME = None


# ============================================================
# 打印 Transform
# ============================================================

def print_transform(title, transform):

    location = transform.translation
    rotation = transform.rotation
    scale = transform.scale3d

    # 四元数转换成欧拉角
    rotator = rotation.rotator()
    
    unreal.log("")
    unreal.log("========== {} ==========".format(title))

    unreal.log(
        "Location: X={:.3f}, Y={:.3f}, Z={:.3f}".format(
            location.x,
            location.y,
            location.z
        )
    )

    unreal.log(
        "Rotation Quaternion: X={:.6f}, Y={:.6f}, Z={:.6f}, W={:.6f}".format(
            rotation.x,
            rotation.y,
            rotation.z,
            rotation.w
        )
    )
    
 # 直接查看角度
    unreal.log(
        "Rotation Degrees: Pitch={:.2f}, Yaw={:.2f}, Roll={:.2f}".format(
            rotator.pitch,
            rotator.yaw,
            rotator.roll
        )
    )

    unreal.log(
        "Scale: X={:.3f}, Y={:.3f}, Z={:.3f}".format(
            scale.x,
            scale.y,
            scale.z
        )
    )

    unreal.log("Full Transform: {}".format(transform))


# ============================================================
# 打印 Sequencer 中的 Rig 和绑定关系
# ============================================================

def print_rig_bindings(rig_proxies):

    unreal.log("")
    unreal.log("========== Control Rig Bindings ==========")

    for index, rig_proxy in enumerate(rig_proxies):

        rig = rig_proxy.control_rig
        binding = rig_proxy.proxy

        unreal.log(
            "Rig[{}]: {}".format(
                index,
                rig.get_name() if rig else "Invalid"
            )
        )

        unreal.log(
            "Binding Name: {}".format(binding.get_name())
        )

        unreal.log(
            "Binding Display Name: {}".format(
                binding.get_display_name()
            )
        )

    unreal.log("===========================================")


# ============================================================
# 根据 Control Rig Binding 获取绑定对象
# ============================================================

def get_bound_objects(sequence, rig_proxy, frame, world):

    binding = rig_proxy.proxy

    # 优先使用当前 Sequencer 的绑定对象查询接口
    try:

        binding_id = unreal.MovieSceneObjectBindingID()

        binding_id.set_editor_property(
            "guid",
            binding.binding_id
        )

        objects = (
            unreal.LevelSequenceEditorBlueprintLibrary
            .get_bound_objects(binding_id)
        )

        if objects:
            return list(objects)

    except Exception as e:

        unreal.log_warning(
            "Direct binding lookup failed: {}".format(str(e))
        )

    # 兼容方式：
    # SequencerTools 在 5.8 中仍提供此方法，但已标记 deprecated。
    try:

        frame_range = unreal.SequencerScriptingRange(
            True,
            True,
            frame,
            frame + 1
        )

        results = unreal.SequencerTools.get_bound_objects(
            world,
            sequence,
            [binding],
            frame_range
        )

        result_objects = []

        for result in results:
            result_objects.extend(result.bound_objects)

        return result_objects

    except Exception as e:

        unreal.log_error(
            "Cannot resolve binding objects: {}".format(str(e))
        )

    return []


# ============================================================
# 从绑定对象中查找 SkeletalMeshComponent
# ============================================================

def get_skeletal_mesh_component(
    objects,
    component_name,
    role_name
):

    components = []

    for obj in objects:

        if isinstance(obj, unreal.SkeletalMeshComponent):

            components.append(obj)

        elif isinstance(obj, unreal.Actor):

            actor_components = obj.get_components_by_class(
                unreal.SkeletalMeshComponent.static_class()
            )

            components.extend(actor_components)

    # 根据配置指定主 Mesh
    if component_name:

        for component in components:

            if component.get_name() == component_name:
                return component

        unreal.log_error(
            "{}: Cannot find Mesh Component: {}".format(
                role_name,
                component_name
            )
        )

        return None

    # 只有一个 Mesh 时自动选择
    if len(components) == 1:
        return components[0]

    # 多个 Mesh 时不能随便取第一个
    if len(components) > 1:

        unreal.log_error(
            "{}: Found multiple SkeletalMeshComponents. "
            "Please configure component name.".format(role_name)
        )

        for component in components:
            unreal.log(
                "Mesh Component: {}".format(component.get_name())
            )

        return None

    unreal.log_error(
        "{}: No SkeletalMeshComponent found.".format(role_name)
    )

    return None


# ============================================================
# 自动查找 Skeletal Mesh 的根骨骼
# ============================================================

def find_root_bone(mesh_component):

    bone_count = mesh_component.get_num_bones()

    for index in range(bone_count):

        bone_name = mesh_component.get_bone_name(index)

        parent_name = mesh_component.get_parent_bone(
            bone_name
        )

        # 根骨骼没有父骨骼
        if str(parent_name).strip().lower() in ("none", ""):

            return bone_name

    return None


# ============================================================
# 获取角色最终整体 Transform
# ============================================================

def get_character_root_transform(
    sequence,
    rig_proxy,
    frame,
    world,
    component_name,
    role_name
):

    objects = get_bound_objects(
        sequence,
        rig_proxy,
        frame,
        world
    )

    if not objects:
        unreal.log_error(
            "{}: Cannot find binding objects.".format(role_name)
        )
        return None

    mesh_component = get_skeletal_mesh_component(
        objects,
        component_name,
        role_name
    )

    if not mesh_component:
        return None

    # 自动查找骨架根骨骼，不使用 Control Rig 控制器名称。
    root_bone = find_root_bone(mesh_component)

    if not root_bone:

        unreal.log_error(
            "{}: Cannot find skeleton root bone.".format(role_name)
        )

        return None

    unreal.log("{} Mesh: {}".format(
        role_name,
        mesh_component.get_name()
    ))

    unreal.log("{} Root Bone: {}".format(
        role_name,
        root_bone
    ))

    # 获取最终求值后的根骨骼世界 Transform
    root_world_transform = mesh_component.get_bone_transform(
        root_bone,
        unreal.RelativeTransformSpace.RTS_WORLD
    )

    return root_world_transform


# ============================================================
# 主函数
# ============================================================

def main():

    sequence = (
        unreal.LevelSequenceEditorBlueprintLibrary
        .get_current_level_sequence()
    )

    if not sequence:
        unreal.log_error("No Level Sequence is open.")
        return

    # 获取当前编辑器世界
    editor_subsystem = unreal.get_editor_subsystem(
        unreal.UnrealEditorSubsystem
    )

    world = editor_subsystem.get_editor_world()

    # 获取 Sequencer 中的两个 Control Rig
    rig_proxies = (
        unreal.ControlRigSequencerLibrary
        .get_control_rigs(sequence)
    )

    if len(rig_proxies) < 2:
        unreal.log_error("Need at least two Control Rigs.")
        return

    # 打印索引与绑定关系
    print_rig_bindings(rig_proxies)

    if ATTACKER_RIG_INDEX >= len(rig_proxies):
        unreal.log_error("Invalid Attacker Rig Index.")
        return

    if VICTIM_RIG_INDEX >= len(rig_proxies):
        unreal.log_error("Invalid Victim Rig Index.")
        return

    # 获取当前时间轴帧
    current_frame = int(
        unreal.LevelSequenceEditorBlueprintLibrary.get_current_time()
    )

    frame = unreal.FrameNumber(current_frame)

    # 强制 Sequencer 更新
    unreal.LevelSequenceEditorBlueprintLibrary.force_update()

    # 获取攻击者整体 Transform
    attacker_world = get_character_root_transform(
        sequence,
        rig_proxies[ATTACKER_RIG_INDEX],
        current_frame,
        world,
        ATTACKER_MESH_COMPONENT_NAME,
        "Attacker"
    )

    # 获取受击者整体 Transform
    victim_world = get_character_root_transform(
        sequence,
        rig_proxies[VICTIM_RIG_INDEX],
        current_frame,
        world,
        VICTIM_MESH_COMPONENT_NAME,
        "Victim"
    )

    if not attacker_world or not victim_world:
        unreal.log_error("Capture failed.")
        return

    # 最终计算：攻击者相对于受击者
    attacker_relative_root = (
        attacker_world.make_relative(victim_world)
    )

    # 打印结果
    print_transform(
        "Attacker Root World Transform",
        attacker_world
    )

    print_transform(
        "Victim Root World Transform",
        victim_world
    )

    print_transform(
        "Attacker Relative Root Transform",
        attacker_relative_root
    )

    unreal.log("")
    unreal.log("========== Capture Success ==========")

    return attacker_relative_root


main()