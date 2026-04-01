# NpzImporter

Unreal Editor plugin for importing **SMPL-X / AMASS `.npz`** files directly into Unreal through a **Blender-based conversion pipeline**.

It converts `.npz` → `.fbx` in the background, then imports the result into Unreal using an existing **SMPL-X skeleton**.

## Features

- Import `.npz` from **Tools -> Import SMPL-X NPZ...**
- Drag-and-drop `.npz` files into the **Content Browser**
- Import into the **current target folder** when dragging into Unreal
- Support both:
  - packed AMASS-style `.npz`
  - split-field SMPL-X `.npz`
- Automatic Blender-side setup for the SMPL-X add-on from a configured path
- Animation-oriented workflow using an existing SMPL-X skeletal asset

## Tested Environment

This plugin was tested by the author with:

- Unreal Engine **5.4**
- Blender **4.2**

Other Unreal / Blender versions may also work, but they have not been verified here and may require your own testing.

You also need the **SMPL-X Blender add-on** package or extracted directory.

> Blender and the SMPL-X add-on are **not bundled** with this plugin.

SMPL-X official download page:

https://smpl-x.is.tue.mpg.de/

## Installation

Copy the plugin into your Unreal project:

```text
<YourProject>/Plugins/NpzImporter
```

Open the project and let Unreal build the plugin.

## Setup

Open:

```text
Edit -> Project Settings -> Plugins -> NPZ Importer
```

Configure:

- **Blender Executable Path**
- **SMPL-X Addon Package Or Directory**
- **Show FBX Import Dialog**
- **Default Skeletal Mesh**

Recommended default skeletal mesh:

```text
/NpzImporter/SKM_SMPLX.SKM_SMPLX
```

## Usage

### Menu Import

```text
Tools -> Import SMPL-X NPZ...
```

### Drag & Drop

Drag a `.npz` file into a folder in the Unreal Content Browser.

The plugin will:

1. run Blender headless
2. convert the `.npz` into an FBX
3. import the generated animation into the target Unreal folder

## Supported NPZ Formats

### Packed format

- `betas`
- `gender`
- `mocap_frame_rate`
- `poses`
- `trans`

### Split-field format

- `betas`
- `gender`
- `mocap_frame_rate`
- `root_orient`
- `pose_body`
- `pose_jaw`
- `pose_eye`
- `pose_hand`
- `trans`

The plugin automatically normalizes split-field input before conversion.

## Notes

- Editor-only plugin
- Blender conversion runs off the editor thread, then Unreal import is executed on the game thread
- Success/failure is reported through Unreal notifications
