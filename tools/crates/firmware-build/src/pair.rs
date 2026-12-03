//! Read-only consistency check for independently built public MCU80, menu and
//! optionally FPGA80 artifacts. It never packages, flashes or qualifies hardware.
use super::{capture, fail, mcu, resources, sha, Result};
use serde_json::{json, Value};
use std::{
    collections::BTreeSet,
    fs,
    path::{Component, Path, PathBuf},
    process::Command,
};

fn regular(path: &Path, limit: u64) -> Result<Vec<u8>> {
    let meta = path.symlink_metadata()?;
    if !meta.file_type().is_file() || meta.len() == 0 || meta.len() > limit {
        return fail("Pair input is not a bounded, nonempty regular file");
    }
    let bytes = fs::read(path)?;
    if bytes.len() as u64 != meta.len() {
        return fail("Pair input changed while being read");
    }
    Ok(bytes)
}

fn receipt(dir: &Path) -> Result<Value> {
    Ok(serde_json::from_slice(&regular(
        &dir.join("receipt.json"),
        2 * 1024 * 1024,
    )?)?)
}

fn check_receipts(mcu: &Value, menu: &Value, head: &str) -> Result<()> {
    if mcu["head"] != head || menu["head"] != head {
        return fail("MCU and menu were not built from this public revision");
    }
    let guard_compiled = mcu["commands"].as_array().is_some_and(|commands| {
        commands.iter().any(|command| {
            command["arguments"].as_str().is_some_and(|arguments| {
                arguments.contains("saturn_main.c")
                    && arguments.contains("-DSAROO_REQUIRED_FPGA_REVISION=128")
            }) && command["success"] == true
        })
    });
    let upgrade_compiled = mcu["commands"].as_array().is_some_and(|commands| {
        commands.iter().any(|command| {
            command["arguments"].as_str().is_some_and(|arguments| {
                arguments.contains("fpga80_upgrade.c")
                    && arguments.contains("-DSAROO_REQUIRED_FPGA_REVISION=128")
            }) && command["success"] == true
        })
    });
    if mcu["success"] != true || menu["success"] != true
        || mcu["required_fpga_revision"] != 128
        || !guard_compiled || !upgrade_compiled
        || mcu["resources"]["elf_flat_bytes_verified"] != true
        || mcu["lto_partition"] != "one"
        || !mcu["conditional_boot_object"].is_null()
        || !menu["button_compile_companions_sha256"]
            .as_object()
            .is_some_and(|x| x.is_empty())
    {
        return fail("Pair requires successful ordinary menu and guarded MCU80 App builds");
    }
    Ok(())
}

fn tracked(repo: &Path, prefix: &str) -> Result<BTreeSet<String>> {
    let result = Command::new("git")
        .arg("-C")
        .arg(repo)
        .args(["ls-files", "-z", "--", prefix])
        .output()?;
    if !result.status.success() {
        return fail("Cannot enumerate paired source revision");
    }
    result
        .stdout
        .split(|byte| *byte == 0)
        .filter(|name| !name.is_empty())
        .map(|name| Ok(std::str::from_utf8(name)?.to_owned()))
        .collect()
}

fn check_sources(repo: &Path, build: &Path, value: &Value, selected: &str) -> Result<usize> {
    let pins = value["source_sha256"].as_object().ok_or("Missing source pins")?;
    if pins.is_empty() || pins.len() > 4096 {
        return fail("Unexpected paired source-pin count");
    }
    let mut own = BTreeSet::new();
    for (name, pin) in pins {
        let path = Path::new(name);
        if path.components().any(|part| !matches!(part, Component::Normal(_))) {
            return fail("Unsafe paired source path");
        }
        let stage: PathBuf = if selected == "Firm_MCU"
            && name.starts_with("Firm_MCU/")
        {
            let rest = name.strip_prefix("Firm_MCU/").unwrap();
            own.insert(name.clone());
            build.join("Firm_MCU").join(rest)
        } else if selected == "Firm_Saturn"
            && name.starts_with("Firm_Saturn/")
        {
            let rest = name.strip_prefix("Firm_Saturn/").unwrap();
            own.insert(name.clone());
            build.join("source").join(rest)
        } else if selected == "Firm_MCU" {
            if let Some(rest) = name.strip_prefix("CMSIS/Core/Include/") {
                build.join("sdk/core").join(rest)
            } else if let Some(rest) = name.strip_prefix("CMSIS/RTOS2/") {
                build.join("sdk/rtos").join(rest)
            } else if let Some(rest) = name.strip_prefix("STM32/Include/") {
                build.join("sdk/stm32").join(rest)
            } else {
                return fail("Unknown MCU input namespace");
            }
        } else {
            return fail("Unknown menu input namespace");
        };
        let expected = pin.as_str().ok_or("Invalid source hash pin")?;
        if sha(&regular(&stage, 8 * 1024 * 1024)?) != expected {
            return fail("Staged paired source differs from its receipt");
        }
        if name.starts_with(selected)
            && sha(&regular(&repo.join(name), 8 * 1024 * 1024)?) != expected
        {
            return fail("Selected public source differs from paired build");
        }
    }
    if own != tracked(repo, selected)? {
        return fail("Selected public source file set differs from paired build");
    }
    Ok(pins.len())
}

fn overlay_version(header: &[u8]) -> Result<u32> {
    let text = std::str::from_utf8(header)?;
    let mut found = None;
    for line in text.lines() {
        let fields: Vec<_> = line.split_whitespace().collect();
        if fields.get(..2) != Some(&["#define", "SD_OVERLAY_VERSION"][..]) {
            continue;
        }
        if found.is_some() || fields.len() != 3 {
            return fail("Ambiguous overlay protocol declaration");
        }
        found = Some(fields[2].trim_end_matches('u').parse::<u32>()?);
    }
    found.ok_or_else(|| "Missing overlay protocol declaration".into())
}

fn check_fpga(repo: &Path, build: &Path) -> Result<(usize, usize, String, String)> {
    const RUNTIME: &str =
        "sha256:d60907a0e1139b4c866760fbc76007971f7330ba1f5d47e99494acf1f8119c29";
    const QSF_ADDITIONS: &str = "\nset_global_assignment -name NUM_PARALLEL_PROCESSORS 2\nset_global_assignment -name SDC_FILE qualification-clock.sdc\nset_global_assignment -name FITTER_EFFORT \"STANDARD FIT\"\n";
    const EXTRA_SDC: &str = "derive_clock_uncertainty\n";
    const PHASES: &[&str] = &[
        "quartus_map", "quartus_fit", "quartus_asm", "quartus_sta", "quartus_cpf",
    ];
    const ARTIFACTS: &[&str] = &[
        "SSMaster.sof", "SSMaster.rbf", "ssmaster.jic", "SSMaster.fit.rpt",
        "SSMaster.sta.rpt", "SSMaster.sta.summary",
    ];
    let receipt = receipt(build)?;
    if receipt["build_complete"] != true
        || receipt["constrained_timing_met"] != true
        || receipt["compiler_inputs_unchanged"] != true
        || receipt["hardware_tested"] != false
        || receipt["external_timing_qualified"] != false
        || receipt["runtime"] != RUNTIME
        || receipt["builder_sha256"]
            != sha(&regular(&repo.join("tools/crates/firmware-build/src/fpga.rs"), 1024 * 1024)?)
        || receipt["java_wrapper_sha256"]
            != sha(&regular(
                &repo.join("tools/crates/firmware-build/fpga/java-wrapper.sh"),
                1024 * 1024,
            )?)
    {
        return fail("FPGA receipt is not the accepted host build profile");
    }
    let phases = receipt["phases"].as_array().ok_or("Missing FPGA build phases")?;
    if phases.len() != PHASES.len()
        || phases.iter().zip(PHASES).any(|(phase, name)| {
            phase["tool"] != *name || phase["complete"] != true
        })
    {
        return fail("FPGA fit did not complete every pinned phase");
    }
    let timing = receipt["timing_slacks"]
        .as_array()
        .ok_or("Missing FPGA timing results")?;
    if timing.is_empty()
        || timing.iter().any(|row| {
            row["type"].as_str().is_none()
                || !row["slack_ns"].as_f64().is_some_and(|slack| {
                    slack.is_finite() && slack >= 0.0 && !slack.is_sign_negative()
                })
        })
    {
        return fail("FPGA constrained-path timing is missing or negative");
    }
    if receipt["compiler_input_manifest_sha256"]
        != sha(&regular(&build.join("compiler-inputs.json"), 16 * 1024 * 1024)?)
    {
        return fail("FPGA compiler-input manifest differs from its receipt");
    }
    let pins = receipt["source_sha256"]
        .as_object()
        .ok_or("Missing FPGA source pins")?;
    if pins.is_empty() || pins.len() > 64 {
        return fail("Unexpected FPGA source-pin count");
    }
    let mut names = BTreeSet::new();
    for (name, pin) in pins {
        let path = Path::new(name);
        if path.components().count() != 2 || !path.starts_with("FPGA") {
            return fail("Unsafe FPGA source path");
        }
        let file = path.file_name().ok_or("Missing FPGA input name")?;
        let expected = pin.as_str().ok_or("Invalid FPGA source pin")?;
        if sha(&regular(&repo.join(path), 2 * 1024 * 1024)?) != expected
            || (name != "FPGA/SSMaster.qsf"
                && sha(&regular(&build.join("source").join(file), 2 * 1024 * 1024)?) != expected)
        {
            return fail("FPGA source differs from the public tree or staged fit");
        }
        names.insert(name.clone());
    }
    if names != tracked(repo, "FPGA")? {
        return fail("FPGA source file set differs from the current public tree");
    }
    let rtl = String::from_utf8(regular(&repo.join("FPGA/SSMaster.v"), 2 * 1024 * 1024)?)?;
    if !rtl.contains("(fsmc_addr[7:0]==8'h02)? 16'h1280")
        || !rtl.contains("(SS_ADDR[5:1]==5'b00_001)? 16'h1280")
    {
        return fail("FPGA source does not expose the matched 1280 revision on both buses");
    }
    if receipt["qsf_additions"] != QSF_ADDITIONS || receipt["extra_sdc"] != EXTRA_SDC {
        return fail("FPGA fit constraints differ from the reviewed builder profile");
    }
    let mut expected_qsf = regular(&repo.join("FPGA/SSMaster.qsf"), 2 * 1024 * 1024)?;
    expected_qsf.extend_from_slice(QSF_ADDITIONS.as_bytes());
    if regular(&build.join("source/SSMaster.qsf"), 2 * 1024 * 1024)? != expected_qsf
        || regular(&build.join("source/qualification-clock.sdc"), 1024 * 1024)?
            != EXTRA_SDC.as_bytes()
    {
        return fail("FPGA fit settings differ from their recorded source");
    }
    let artifacts = receipt["artifacts"]
        .as_object()
        .ok_or("Missing FPGA artifact pins")?;
    if artifacts.len() != ARTIFACTS.len() {
        return fail("Unexpected FPGA artifact set");
    }
    let mut rbf = None;
    for name in ARTIFACTS {
        let bytes = regular(&build.join("source/output_files").join(name), 64 * 1024 * 1024)?;
        if artifacts[*name]["bytes"] != bytes.len() || artifacts[*name]["sha256"] != sha(&bytes) {
            return fail("FPGA artifact differs from its fit receipt");
        }
        if *name == "SSMaster.rbf" {
            rbf = Some(bytes);
        }
    }
    let raw = rbf.ok_or("Missing FPGA configuration image")?;
    if raw.len() > 31 * 4096 {
        return fail("FPGA80 RBF exceeds the selected flash sector extent");
    }
    let bytes = raw.len();
    let hash = sha(&raw);
    let mut encoded: Vec<u8> = raw.into_iter().map(u8::reverse_bits).collect();
    encoded.resize(31 * 4096, 0xff);
    Ok((pins.len(), bytes, hash, sha(&encoded)))
}

fn upgrade_pin<'a>(header: &'a str, name: &str) -> Result<&'a str> {
    let mut values = header.lines().filter_map(|line| {
        let mut fields = line.split_whitespace();
        match (fields.next(), fields.next()) {
            (Some("#define"), Some(key)) if key == name => fields.next(),
            _ => None,
        }
    });
    let value = values.next().ok_or("Missing FPGA80 upgrade image pin")?;
    if values.next().is_some() {
        return fail("Duplicate FPGA80 upgrade image pin");
    }
    Ok(value)
}

fn check_upgrade_pins(repo: &Path, fpga: &(usize, usize, String, String)) -> Result<()> {
    let header = String::from_utf8(regular(
        &repo.join("Firm_MCU/Main/fpga80_upgrade.h"),
        16 * 1024,
    )?)?;
    let size = upgrade_pin(&header, "FPGA80_RBF_BYTES")?
        .trim_end_matches('u')
        .parse::<usize>()?;
    let flash_size = upgrade_pin(&header, "FPGA80_FLASH_BYTES")?
        .trim_end_matches('u')
        .parse::<usize>()?;
    let raw_hash = upgrade_pin(&header, "FPGA80_RBF_SHA256")?.trim_matches('"');
    let flash_hash = upgrade_pin(&header, "FPGA80_FLASH_SHA256")?.trim_matches('"');
    if size != fpga.1 || flash_size != 31 * 4096 || raw_hash != fpga.2
        || flash_hash != fpga.3
    {
        return fail("Guarded MCU upgrade pins differ from the selected FPGA80 RBF");
    }
    Ok(())
}

pub fn inspect(repo: &Path, mcu_dir: &Path, menu_dir: &Path, fpga_dir: Option<&Path>) -> Result<()> {
    let repo = repo.canonicalize()?;
    if !repo.join("Firm_MCU/ssmaster.uvprojx").is_file()
        || !repo.join("Firm_Saturn/Makefile").is_file() {
        return fail("Expected the public SAROO source tree");
    }
    let dirty = capture(
        Command::new("git")
            .arg("-C")
            .arg(&repo)
            .args(["status", "--porcelain", "--", "Firm_MCU", "Firm_Saturn", "FPGA"]),
    )?;
    if !dirty.is_empty() {
        return fail("Selected firmware source is dirty or untracked");
    }
    let head = capture(
        Command::new("git")
            .arg("-C")
            .arg(&repo)
            .args(["rev-parse", "HEAD"]),
    )?;
    let mcu = receipt(mcu_dir)?;
    let menu = receipt(menu_dir)?;
    check_receipts(&mcu, &menu, &head)?;
    let mcu_sources = check_sources(&repo, mcu_dir, &mcu, "Firm_MCU")?;
    let menu_sources = check_sources(&repo, menu_dir, &menu, "Firm_Saturn")?;
    let mcu_protocol = overlay_version(&regular(
        &mcu_dir.join("Firm_MCU/Saturn/cdc.h"),
        8 * 1024 * 1024,
    )?)?;
    let menu_protocol = overlay_version(&regular(
        &menu_dir.join("source/main.h"),
        8 * 1024 * 1024,
    )?)?;
    if mcu_protocol != 4 || menu_protocol != mcu_protocol {
        return fail("MCU and menu overlay protocol versions do not match the reviewed release");
    }

    let mcu_elf = regular(&mcu_dir.join("qualification.elf"), 8 * 1024 * 1024)?;
    let mcu_image = regular(&mcu_dir.join("qualification.bin"), 65536)?;
    let loads = mcu::verify_flat_load_image(&mcu_elf, &mcu_image)?;
    if mcu["resources"]["elf_sha256"] != sha(&mcu_elf)
        || mcu["resources"]["flat_image_sha256"] != sha(&mcu_image)
        || mcu["resources"]["image_load_bytes"] != mcu_image.len()
        || mcu["resources"]["elf_load_segments"] != loads {
        return fail("MCU artifact or ELF load proof differs from its receipt");
    }

    let menu_elf = regular(&menu_dir.join("source/ssfirm.elf"), 8 * 1024 * 1024)?;
    let menu_image = regular(&menu_dir.join("source/ssfirm.bin"), 524288)?;
    let font = regular(&menu_dir.join("source/font_cjk.bin"), 524288)?;
    if menu["resources"] != resources(&menu_elf, &menu_image, &font)? {
        return fail("Menu artifact or resource proof differs from its receipt");
    }

    let fpga = fpga_dir.map(|dir| check_fpga(&repo, dir)).transpose()?;
    if let Some(ref image) = fpga {
        check_upgrade_pins(&repo, image)?;
    }

    println!("{}", serde_json::to_string_pretty(&json!({
        "status":if fpga.is_some() {"host_mcu_menu_fpga_build_checked"} else {"host_mcu_menu_pair_checked"}, "head":head,
        "required_fpga_revision":128, "mcu_source_pins":mcu_sources,
        "menu_source_pins":menu_sources, "overlay_protocol_version":mcu_protocol,
        "mcu_image_bytes":mcu_image.len(),
        "menu_image_bytes":menu_image.len(),
        "mcu_image_sha256":sha(&mcu_image), "menu_image_sha256":sha(&menu_image),
        "fpga_source_pins":fpga.as_ref().map(|value| value.0),
        "fpga_image_bytes":fpga.as_ref().map(|value| value.1),
        "fpga_image_sha256":fpga.as_ref().map(|value| &value.2),
        "fpga_flash_sha256":fpga.as_ref().map(|value| &value.3),
        "installable":false, "fpga_image_included":fpga.is_some(),
        "limits":"Host source/artifact consistency only; FPGA80 flash admission, external timing and Saturn qualification remain separate"
    }))?);
    Ok(())
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn pairing_requires_one_revision_and_the_guarded_ordinary_profiles() {
        let head = "0123456789012345678901234567890123456789";
        let mcu = json!({"head":head,"success":true,"required_fpga_revision":128,
            "commands":[
                {"arguments":"saturn_main.c -DSAROO_REQUIRED_FPGA_REVISION=128","success":true},
                {"arguments":"fpga80_upgrade.c -DSAROO_REQUIRED_FPGA_REVISION=128","success":true}
            ],
            "lto_partition":"one","resources":{"elf_flat_bytes_verified":true}});
        let menu = json!({"head":head,"success":true,"button_compile_companions_sha256":{}});
        assert!(check_receipts(&mcu, &menu, head).is_ok());
        for field in ["head", "success", "required_fpga_revision", "lto_partition"] {
            let mut bad = mcu.clone();
            bad[field] = Value::Null;
            assert!(check_receipts(&bad, &menu, head).is_err(), "{field}");
        }
        let mut bad = mcu.clone();
        bad["commands"][0]["arguments"] = json!("saturn_main.c");
        assert!(check_receipts(&bad, &menu, head).is_err());
        bad = mcu.clone();
        bad["commands"][1]["arguments"] = json!("fpga80_upgrade.c");
        assert!(check_receipts(&bad, &menu, head).is_err());
        let mut bad = menu.clone();
        bad["button_compile_companions_sha256"] = json!({"test":"present"});
        assert!(check_receipts(&mcu, &bad, head).is_err());
        bad = menu.clone();
        bad["head"] = json!("stale");
        assert!(check_receipts(&mcu, &bad, head).is_err());
    }

    #[test]
    fn overlay_protocol_declarations_are_single_and_typed() {
        assert_eq!(overlay_version(b"#define SD_OVERLAY_VERSION 4u\n").unwrap(), 4);
        assert!(overlay_version(b"#define SD_OVERLAY_VERSION 4u\n#define SD_OVERLAY_VERSION 4u\n")
            .is_err());
        assert!(overlay_version(b"#define SD_OVERLAY_VERSION invalid\n").is_err());
        assert!(overlay_version(b"#define OTHER 4u\n").is_err());
    }

    #[test]
    fn upgrade_pins_are_unique_and_exact() {
        let source = "#define FPGA80_RBF_BYTES 124910u\n#define FPGA80_RBF_SHA256 \"abc\"\n";
        assert_eq!(upgrade_pin(source, "FPGA80_RBF_BYTES").unwrap(), "124910u");
        assert_eq!(upgrade_pin(source, "FPGA80_RBF_SHA256").unwrap(), "\"abc\"");
        assert!(upgrade_pin(source, "FPGA80_FLASH_BYTES").is_err());
        assert!(upgrade_pin(&format!("{source}{source}"), "FPGA80_RBF_BYTES").is_err());
    }
}
