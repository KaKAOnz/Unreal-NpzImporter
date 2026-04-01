import addon_utils
import argparse
import bpy
import importlib
from math import radians
import os
import shutil
import sys
import tempfile


ADDON_MODULE = "smplx_blender_addon"


def fail(message, exit_code=1):
    print(f"ERROR: {message}")
    raise SystemExit(exit_code)


def parse_args():
    argv = []
    if "--" in sys.argv:
        argv = sys.argv[sys.argv.index("--") + 1:]

    parser = argparse.ArgumentParser(description="Convert SMPL-X NPZ to Unreal-ready FBX")
    parser.add_argument("--input", required=True, help="Input NPZ file path")
    parser.add_argument("--output", required=True, help="Output FBX file path")
    parser.add_argument(
        "--addon-path",
        default=os.environ.get("NPZIMPORTER_SMPLX_ADDON_PATH", ""),
        help="Path to the SMPL-X addon zip or directory",
    )
    parser.add_argument(
        "--blender-user-scripts",
        default=os.environ.get("BLENDER_USER_SCRIPTS", ""),
        help="Optional Blender user scripts directory override",
    )
    args = parser.parse_args(argv)
    args.input = os.path.abspath(args.input)
    args.output = os.path.abspath(args.output)
    args.addon_path = os.path.abspath(args.addon_path) if args.addon_path else ""
    args.blender_user_scripts = os.path.abspath(args.blender_user_scripts) if args.blender_user_scripts else ""
    return args


def clear_scene():
    bpy.ops.object.select_all(action='SELECT')
    bpy.ops.object.delete(use_global=False)
    for collection in (
        bpy.data.meshes,
        bpy.data.armatures,
        bpy.data.materials,
        bpy.data.actions,
        bpy.data.images,
    ):
        for block in list(collection):
            if block.users == 0:
                collection.remove(block)


def refresh_addon_registry():
    importlib.invalidate_caches()
    if hasattr(addon_utils, "modules_refresh"):
        addon_utils.modules_refresh()
    addon_utils.modules()


def ensure_directory_writable(directory_path, reason):
    try:
        os.makedirs(directory_path, exist_ok=True)
    except OSError as exc:
        fail(f"Could not create Blender addon directory '{directory_path}' for {reason}: {exc}")

    try:
        fd, temp_path = tempfile.mkstemp(prefix="npzimporter_", dir=directory_path)
        os.close(fd)
        os.remove(temp_path)
    except OSError as exc:
        fail(
            f"Blender addon directory is not writable: {directory_path}. "
            f"Update permissions or BLENDER_USER_SCRIPTS. Underlying error: {exc}"
        )


def get_user_addons_dir(user_scripts_override):
    if user_scripts_override:
        scripts_root = user_scripts_override
        addons_dir = scripts_root if os.path.basename(scripts_root.rstrip(os.sep)) == "addons" else os.path.join(scripts_root, "addons")
    else:
        addons_dir = bpy.utils.user_resource('SCRIPTS', path="addons", create=True)
        if not addons_dir:
            fail(
                "Blender did not provide a writable user addon directory. "
                "Set BLENDER_USER_SCRIPTS to a writable location and retry."
            )

    addons_dir = os.path.abspath(addons_dir)
    ensure_directory_writable(addons_dir, "SMPL-X addon installation")
    return addons_dir


def resolve_directory_addon_source(addon_path):
    direct_init = os.path.join(addon_path, "__init__.py")
    nested_source = os.path.join(addon_path, ADDON_MODULE)
    nested_init = os.path.join(nested_source, "__init__.py")

    if os.path.isfile(direct_init):
        module_name = os.path.basename(os.path.normpath(addon_path))
        if module_name != ADDON_MODULE:
            fail(
                f"Addon directory '{addon_path}' must be named '{ADDON_MODULE}' or contain a "
                f"'{ADDON_MODULE}' subdirectory."
            )
        return addon_path

    if os.path.isfile(nested_init):
        return nested_source

    fail(
        f"Unsupported addon directory '{addon_path}'. Provide a .zip file, the '{ADDON_MODULE}' "
        f"directory itself, or a folder containing '{ADDON_MODULE}/__init__.py'."
    )


def install_addon_from_zip(addon_zip_path):
    try:
        result = bpy.ops.preferences.addon_install(filepath=addon_zip_path, overwrite=True)
    except Exception as exc:
        fail(f"Failed to install SMPL-X addon zip '{addon_zip_path}': {exc}")

    if 'FINISHED' not in result:
        fail(f"Blender rejected SMPL-X addon zip '{addon_zip_path}': {result}")


def install_addon_from_directory(addon_dir_path, user_addons_dir):
    source_dir = resolve_directory_addon_source(addon_dir_path)
    target_dir = os.path.join(user_addons_dir, ADDON_MODULE)

    try:
        addon_utils.disable(ADDON_MODULE, default_set=True)
    except Exception:
        pass

    try:
        if os.path.exists(target_dir):
            shutil.rmtree(target_dir)
        shutil.copytree(source_dir, target_dir)
    except Exception as exc:
        fail(
            f"Failed to copy SMPL-X addon directory into '{target_dir}'. "
            f"Check write permissions and retry. Underlying error: {exc}"
        )


def install_addon_if_needed(addon_path, user_scripts_override):
    enabled, loaded = addon_utils.check(ADDON_MODULE)
    available_modules = {module.__name__ for module in addon_utils.modules()}
    if enabled and loaded and hasattr(bpy.context.window_manager, "smplx_tool"):
        return

    if loaded or ADDON_MODULE in available_modules:
        return

    if not addon_path:
        fail(
            "SMPL-X addon is not available in Blender and no addon path was provided. "
            "Set the addon path in Unreal Project Settings > Plugins > NPZ Importer."
        )

    if not os.path.exists(addon_path):
        fail(f"Configured SMPL-X addon path does not exist: {addon_path}")

    user_addons_dir = get_user_addons_dir(user_scripts_override)
    print(f"INFO: Using Blender addon directory: {user_addons_dir}")

    if os.path.isfile(addon_path):
        if not addon_path.lower().endswith(".zip"):
            fail(f"Unsupported addon file '{addon_path}'. Only .zip packages are supported for file installs.")
        install_addon_from_zip(addon_path)
    elif os.path.isdir(addon_path):
        install_addon_from_directory(addon_path, user_addons_dir)
    else:
        fail(f"Unsupported SMPL-X addon path: {addon_path}")

    refresh_addon_registry()


def ensure_addon_enabled(addon_path, user_scripts_override):
    install_addon_if_needed(addon_path, user_scripts_override)

    enabled, loaded = addon_utils.check(ADDON_MODULE)
    if not loaded:
        refresh_addon_registry()
        enabled, loaded = addon_utils.check(ADDON_MODULE)
    if not loaded:
        fail(f"SMPL-X addon module '{ADDON_MODULE}' is still unavailable after installation.")

    if not enabled:
        try:
            addon_utils.enable(ADDON_MODULE, default_set=True, persistent=True)
        except Exception as exc:
            fail(f"SMPL-X addon installation succeeded but enabling '{ADDON_MODULE}' failed: {exc}")
        enabled, loaded = addon_utils.check(ADDON_MODULE)

    if not enabled:
        fail(f"SMPL-X addon could not be enabled after installation: {ADDON_MODULE}")

    wm = bpy.context.window_manager
    if not hasattr(wm, "smplx_tool"):
        fail("SMPL-X addon was enabled but WindowManager.smplx_tool is unavailable. The addon install may be incomplete.")


def normalize_npz(input_path):
    import numpy as np

    with np.load(input_path) as data:
        if "poses" in data.files:
            return input_path, None

        split_keys = ["root_orient", "pose_body", "pose_jaw", "pose_eye", "pose_hand"]
        missing_split = [k for k in split_keys if k not in data.files]
        if missing_split:
            fail(f"NPZ missing 'poses' and split keys: {', '.join(missing_split)}")

        try:
            root_orient = data["root_orient"]
            pose_body = data["pose_body"]
            pose_jaw = data["pose_jaw"]
            pose_eye = data["pose_eye"]
            pose_hand = data["pose_hand"]

            for k, v, expected_dim in [
                ("root_orient", root_orient, 3),
                ("pose_body", pose_body, 63),
                ("pose_jaw", pose_jaw, 3),
                ("pose_eye", pose_eye, 6),
                ("pose_hand", pose_hand, 90),
            ]:
                if len(v.shape) != 2 or v.shape[1] != expected_dim:
                    fail(f"Invalid shape for {k}: {v.shape}, expected (N, {expected_dim})")

            num_frames = root_orient.shape[0]
            for k, v in [
                ("pose_body", pose_body),
                ("pose_jaw", pose_jaw),
                ("pose_eye", pose_eye),
                ("pose_hand", pose_hand),
            ]:
                if v.shape[0] != num_frames:
                    fail(f"Frame count mismatch: root_orient has {num_frames}, but {k} has {v.shape[0]}")

            poses = np.concatenate([root_orient, pose_body, pose_jaw, pose_eye, pose_hand], axis=1)
            if poses.shape[1] != 165:
                fail(f"Concatenated poses width is {poses.shape[1]}, expected 165")

            trans = data["trans"] if "trans" in data.files else np.zeros((num_frames, 3))
            if trans.shape[0] != num_frames:
                fail(f"Frame count mismatch: root_orient has {num_frames}, but trans has {trans.shape[0]}")

            normalized_data = {
                "poses": poses,
                "trans": trans,
                "betas": data["betas"] if "betas" in data.files else np.zeros(10),
                "gender": data["gender"] if "gender" in data.files else "neutral",
                "mocap_frame_rate": data["mocap_frame_rate"] if "mocap_frame_rate" in data.files else 30,
            }

            fd, temp_path = tempfile.mkstemp(suffix=".npz")
            os.close(fd)
            np.savez(temp_path, **normalized_data)
            return temp_path, temp_path

        except Exception as e:
            fail(f"Failed to normalize NPZ: {e}")


def load_npz_metadata(npz_path):
    import numpy as np

    with np.load(npz_path) as data:
        required = {"betas", "gender", "mocap_frame_rate", "poses", "trans"}
        missing = sorted(required.difference(data.files))
        if missing:
            fail(f"Missing NPZ keys: {', '.join(missing)}")

        gender_value = data["gender"]
        gender = str(gender_value.item() if getattr(gender_value, "shape", ()) == () else gender_value.tolist())
        mocap_fps = int(round(float(data["mocap_frame_rate"].item())))

    if gender not in {"female", "male", "neutral"}:
        fail(f"Unsupported SMPL-X gender value: {gender}")
    if mocap_fps < 1:
        fail(f"Invalid mocap frame rate: {mocap_fps}")

    return gender, mocap_fps


def get_active_smplx_mesh():
    obj = bpy.context.view_layer.objects.active
    if obj and obj.type == 'MESH' and obj.parent and obj.parent.type == 'ARMATURE':
        return obj
    for candidate in bpy.data.objects:
        if candidate.type == 'MESH' and candidate.parent and candidate.parent.type == 'ARMATURE':
            return candidate
    fail("No imported SMPL-X mesh found")


def get_smplx_armature():
    mesh_obj = get_active_smplx_mesh()
    armature_obj = mesh_obj.parent
    if armature_obj is None or armature_obj.type != 'ARMATURE':
        fail("Imported SMPL-X armature was not found")
    return armature_obj


def make_mesh_active(mesh_obj):
    active_obj = bpy.context.view_layer.objects.active
    if active_obj is not None and active_obj.mode != 'OBJECT':
        bpy.ops.object.mode_set(mode='OBJECT')
    bpy.ops.object.select_all(action='DESELECT')
    mesh_obj.select_set(True)
    if mesh_obj.parent:
        mesh_obj.parent.select_set(True)
    bpy.context.view_layer.objects.active = mesh_obj
    if bpy.context.object != mesh_obj or bpy.context.object.type != 'MESH':
        fail("Could not set SMPL-X mesh as active object")


def import_animation(npz_path, gender, target_fps):
    wm_tool = bpy.context.window_manager.smplx_tool
    wm_tool.smplx_gender = gender
    wm_tool.smplx_handpose = "flat"

    result = bpy.ops.object.smplx_add_animation(
        'EXEC_DEFAULT',
        filepath=npz_path,
        anim_format='AMASS',
        rest_position='GROUNDED',
        hand_reference='FLAT',
        keyframe_corrective_pose_weights=False,
        target_framerate=target_fps,
    )
    if 'FINISHED' not in result:
        fail(f"Animation import failed: {result}")


def export_unreal_fbx(output_path, armature_obj):
    active_obj = bpy.context.view_layer.objects.active
    if active_obj is not None and active_obj.mode != 'OBJECT':
        bpy.ops.object.mode_set(mode='OBJECT')

    original_armature_name = armature_obj.name
    original_rotation = tuple(armature_obj.rotation_euler)
    original_scale = tuple(armature_obj.scale)
    armature_obj.name = "SMPLX-neutral"

    bpy.ops.object.select_all(action='DESELECT')
    armature_obj.select_set(True)
    bpy.context.view_layer.objects.active = armature_obj

    try:
        armature_obj.rotation_euler = (radians(-90), 0, 0)
        bpy.ops.object.transform_apply(location=False, rotation=True, scale=False)
        armature_obj.rotation_euler = (radians(90), 0, 0)

        armature_obj.scale = (100, 100, 100)
        if armature_obj.animation_data is not None and armature_obj.animation_data.action is not None:
            action = armature_obj.animation_data.action
            for fcurve in action.fcurves:
                if fcurve.data_path.endswith("location"):
                    for keyframe_point in fcurve.keyframe_points:
                        keyframe_point.co[1] = keyframe_point.co[1] * 100
                        keyframe_point.handle_left[1] = keyframe_point.handle_left[1] * 100
                        keyframe_point.handle_right[1] = keyframe_point.handle_right[1] * 100

        bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)

        result = bpy.ops.export_scene.fbx(
            'EXEC_DEFAULT',
            filepath=output_path,
            use_selection=True,
            object_types={'ARMATURE'},
            use_visible=True,
            apply_scale_options='FBX_SCALE_ALL',
            use_custom_props=True,
            use_mesh_modifiers=False,
            mesh_smooth_type='OFF',
            use_armature_deform_only=True,
            add_leaf_bones=False,
            armature_nodetype='NULL',
            bake_anim=True,
            bake_anim_use_all_bones=True,
            bake_anim_use_nla_strips=False,
            bake_anim_use_all_actions=False,
            bake_anim_simplify_factor=0,
        )
        if 'FINISHED' not in result:
            fail(f"FBX export failed: {result}")
        if not os.path.exists(output_path):
            fail(f"Expected FBX was not written: {output_path}")
    finally:
        armature_obj.rotation_euler = original_rotation
        armature_obj.scale = original_scale
        armature_obj.name = original_armature_name


def main():
    args = parse_args()
    if not os.path.exists(args.input):
        fail(f"Input NPZ not found: {args.input}")

    ensure_addon_enabled(args.addon_path, args.blender_user_scripts)

    output_dir = os.path.dirname(args.output)
    if output_dir:
        os.makedirs(output_dir, exist_ok=True)

    clear_scene()

    normalized_path, temp_path = normalize_npz(args.input)
    try:
        gender, mocap_fps = load_npz_metadata(normalized_path)
        target_fps = mocap_fps

        import_animation(normalized_path, gender, target_fps)
        armature_obj = get_smplx_armature()
        export_unreal_fbx(args.output, armature_obj)

        print(f"SUCCESS: imported {args.input}")
        if temp_path:
            print(f"INFO: used temporary normalized NPZ: {temp_path}")
        print(f"SUCCESS: wrote {args.output}")
    finally:
        if temp_path and os.path.exists(temp_path):
            try:
                os.remove(temp_path)
            except Exception as e:
                print(f"WARNING: Failed to remove temporary file {temp_path}: {e}")


if __name__ == "__main__":
    main()
