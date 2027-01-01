plugins {
    alias(libs.plugins.android.application)
    alias(libs.plugins.kotlin.android)
}

// CI passes -PtestBuild=<run number>: a new number for each build, so that an updater sees it.
val testBuild = providers.gradleProperty("testBuild").orNull?.toInt()

// GPL-3.0 and AGPL-3.0 tie the notices to the binary, so the APK carries them in assets/licenses/.
val repo = rootProject.projectDir.parentFile
val licences = tasks.register<Copy>("licences") {
    into(layout.buildDirectory.dir("licences/licenses"))
    from(repo.resolve("LICENSE"), repo.resolve("NOTICE.md"), repo.resolve("engine.pin"))
    from(repo.resolve("sounds/SOURCES.tsv"))
    from(repo.resolve("sounds/LICENSE-CC0.txt"))
    from(repo.resolve("engine/native/synths/va/mono/mz101/LICENSE")) { rename { "LICENSE-AGPL-3.0.txt" } }
    from(repo.resolve("engine/CREDITS.md")) { rename { "ENGINE-CREDITS.md" } }
    from(repo.resolve("engine/THIRD-PARTY-NOTICES.md")) { rename { "ENGINE-THIRD-PARTY-NOTICES.md" } }
    from(repo.resolve("engine/docs/licenses")) { into("engine-licenses") }
}

android {
    namespace = "io.github.one_2.tranceradio"
    compileSdk {
        version = release(36)
    }
    ndkVersion = "27.0.12077973"

    defaultConfig {
        applicationId = "io.github.one_2.tranceradio"
        minSdk = 26
        targetSdk = 35
        versionCode = if (testBuild != null) 100000 + testBuild else 1
        versionName = if (testBuild != null) "mobile-test-$testBuild" else "dev"
        ndk {
            abiFilters += "arm64-v8a"
        }
        externalNativeBuild {
            cmake {
                // 16 KB pages (Android 15+).
                arguments += "-DANDROID_SUPPORT_FLEXIBLE_PAGE_SIZES=ON"
                // Only the app's library and what it links, not the engine's other targets.
                targets += "tranceradio"
            }
        }
    }

    externalNativeBuild {
        cmake {
            path = file("src/main/cpp/CMakeLists.txt")
            version = "3.22.1"
        }
    }

    sourceSets {
        getByName("main") {
            assets.srcDir(layout.buildDirectory.dir("licences"))
        }
    }

    dependenciesInfo {
        includeInApk = false
        includeInBundle = false
    }

    // The release build is left unsigned; CI signs it (.github/workflows/app.yml).
    lint {
        checkReleaseBuilds = false
    }
    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_11
        targetCompatibility = JavaVersion.VERSION_11
    }
    kotlinOptions {
        jvmTarget = "11"
    }
}

tasks.named("preBuild") { dependsOn(licences) }
