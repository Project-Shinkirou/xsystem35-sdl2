use serde_json::json;
use std::{env, fs, path::PathBuf, process::Command};

fn run(cmd: &mut Command) {
    assert!(
        cmd.status().expect("launch native build").success(),
        "{cmd:?}"
    );
}

fn main() {
    let target = env::var("TARGET").unwrap();
    assert_eq!(target, "x86_64-unknown-linux-gnu");
    let root = PathBuf::from(env!("CARGO_MANIFEST_DIR"))
        .join("../..")
        .canonicalize()
        .unwrap();
    let kit = PathBuf::from(env::var_os("SHINKI_COREKIT").expect("use .shinki/core-ci.py"));
    let out = PathBuf::from(env::var_os("OUT_DIR").unwrap());
    let build = out.join("cmake");
    println!("cargo:rerun-if-env-changed=SHINKI_COREKIT");
    println!("cargo:rerun-if-changed=build.rs");
    println!(
        "cargo:rerun-if-changed={}",
        kit.join("Source/FamilyApi/shinki-emu-abi/include")
            .display()
    );
    for input in [
        "src",
        "modules",
        "shinki",
        "CMakeLists.txt",
        "config.h.in",
        "fonts",
        "po",
        "licenses",
    ] {
        println!("cargo:rerun-if-changed={}", root.join(input).display());
    }
    run(Command::new("cmake")
        .arg("-S")
        .arg(&root)
        .arg("-B")
        .arg(&build)
        .args([
            "-G",
            "Ninja",
            "-DCMAKE_BUILD_TYPE=Release",
            "-DCMAKE_CXX_STANDARD=17",
        ])
        .args([
            "-DSHINKI_CORE=ON",
            "-DXSYSTEM35_SDL_VERSION=2",
            "-DENABLE_DEBUGGER=OFF",
        ])
        .arg(format!(
            "-DCOREKIT_INCLUDE={}/Source/FamilyApi/shinki-emu-abi/include",
            kit.display()
        )));
    run(Command::new("cmake").arg("--build").arg(&build).args([
        "--parallel",
        "2",
        "--target",
        "shinki_emu_xsystem35",
        "xsystem35",
    ]));
    let asset =
        |src: PathBuf, dest: &str| json!({"source":src.canonicalize().unwrap(),"dest":dest});
    let library = build
        .join("shinki/shinki_emu_xsystem35.so")
        .canonicalize()
        .unwrap();
    let report = json!({
        "plugin_id":"shinki-emu-xsystem35", "target":target,"artifact_kind":"native-shared","native_library":library,
        "resources":[asset(build.join("src/xsystem35"), "Resources/xsystem35"),
            asset(root.join("fonts/MTLc3m.ttf"), "Resources/fonts/MTLc3m.ttf"),
            asset(root.join("fonts/mincho.ttf"), "Resources/fonts/mincho.ttf")],
        "licenses":[asset(root.join("COPYING"),"licenses/COPYING"),
            asset(root.join("licenses"),"licenses/upstream")]
    });
    fs::write(
        out.join("core-build.json"),
        serde_json::to_vec(&report).unwrap(),
    )
    .unwrap();
}
