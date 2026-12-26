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
    let android = target.ends_with("-linux-android");
    let mac = target.ends_with("-apple-darwin");
    let windows = target == "x86_64-pc-windows-msvc";
    let arch = target.split('-').next().unwrap();
    assert!(matches!(arch, "aarch64" | "x86_64"));
    assert!(android || mac || windows || target == "x86_64-unknown-linux-gnu");
    // Keep Cargo's absolute spelling. A Windows verbatim path prevents NDK
    // Clang from resolving modules/../src when CMake assembles include flags.
    let root = std::path::Path::new(env!("CARGO_MANIFEST_DIR"))
        .ancestors()
        .nth(2)
        .unwrap();
    let kit = PathBuf::from(env::var_os("SHINKI_COREKIT").expect("use .shinki/core-ci.py"));
    let out = PathBuf::from(env::var_os("OUT_DIR").unwrap());
    let build = out.join("cmake");
    println!("cargo:rerun-if-env-changed=SHINKI_COREKIT");
    println!("cargo:rerun-if-env-changed=ANDROID_NDK_HOME");
    println!("cargo:rerun-if-env-changed=SHINKI_EMU_ANDROID_NATIVE_API");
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
    let mut configure = Command::new("cmake");
    if windows {
        configure.args([
            "-DCMAKE_C_COMPILER=gcc",
            "-DCMAKE_CXX_COMPILER=g++",
            "-DCMAKE_RC_COMPILER=windres",
        ]);
    } else if android {
        let ndk = PathBuf::from(env::var_os("ANDROID_NDK_HOME").expect("Android NDK"));
        let toolchain = ndk.join("build/cmake/android.toolchain.cmake");
        let api = env::var("SHINKI_EMU_ANDROID_NATIVE_API").unwrap_or("28".into());
        let abi = if arch == "aarch64" {
            "arm64-v8a"
        } else {
            "x86_64"
        };
        configure
            .arg(format!("-DCMAKE_TOOLCHAIN_FILE={}", toolchain.display()))
            .arg(format!("-DANDROID_ABI={abi}"))
            .arg(format!("-DANDROID_PLATFORM=android-{api}"))
            .arg("-DANDROID_STL=c++_static");
    } else if mac {
        let slice = if arch == "aarch64" { "arm64" } else { "x86_64" };
        configure.arg(format!("-DCMAKE_OSX_ARCHITECTURES={slice}"));
    }
    run(configure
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
    let jobs = env::var("CMAKE_BUILD_PARALLEL_LEVEL").unwrap_or("1".into());
    run(Command::new("cmake").arg("--build").arg(&build).args([
        "--parallel",
        &jobs,
        "--target",
        "shinki_emu_xsystem35",
        "xsystem35",
    ]));
    let asset =
        |src: PathBuf, dest: &str| json!({"source":src.canonicalize().unwrap(),"dest":dest});
    let ext = if mac {
        "dylib"
    } else if windows {
        "dll"
    } else {
        "so"
    };
    let library = build
        .join(format!("shinki/shinki_emu_xsystem35.{ext}"))
        .canonicalize()
        .unwrap();
    let mut resources = vec![
        asset(root.join("fonts/MTLc3m.ttf"), "Resources/fonts/MTLc3m.ttf"),
        asset(root.join("fonts/mincho.ttf"), "Resources/fonts/mincho.ttf"),
    ];
    if windows {
        resources.push(asset(
            build.join("src/xsystem35.exe"),
            "Resources/xsystem35.exe",
        ));
    } else if !android {
        resources.push(asset(build.join("src/xsystem35"), "Resources/xsystem35"));
    }
    let mut licenses = vec![
        asset(root.join("COPYING"), "licenses/COPYING"),
        asset(root.join("licenses"), "licenses/upstream"),
    ];
    if mac || android || windows {
        licenses.push(asset(build.join("notices"), "licenses/dependencies"));
    }
    let report = json!({
        "plugin_id":"shinki-emu-xsystem35", "target":target,"artifact_kind":"native-shared","native_library":library,
        "resources": resources, "licenses": licenses
    });
    fs::write(
        out.join("core-build.json"),
        serde_json::to_vec(&report).unwrap(),
    )
    .unwrap();
}
