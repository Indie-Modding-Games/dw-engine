import java.util.Properties
import org.jetbrains.kotlin.gradle.dsl.JvmTarget

plugins {
    id("com.android.application")
    id("org.jetbrains.kotlin.android")
    id("rust")
}

// The repository's root: the game's Java (SDL and DweActivity) and the files the packaging script stages are beside the launcher.
val repoRoot = file("../../../../../..")

val tauriProperties = Properties().apply {
    val propFile = file("tauri.properties")
    if (propFile.exists()) {
        propFile.inputStream().use { load(it) }
    }
}

android {
    compileSdk = 37
    // The namespace is the package of the launcher's Kotlin and of the Rust JNI names; the app's id is the game's, so an
    // install updates the game that is on the phone (same package, same debug key) and keeps its files/.
    namespace = "org.indie_modding_games.dwe_launcher"
    defaultConfig {
        manifestPlaceholders["usesCleartextTraffic"] = "false"
        applicationId = "com.indiemoddinggames.dwe"
        // The game's own minimum: Vulkan 1.3 and the window metrics of Android 13.
        minSdk = 33
        targetSdk = 37
        versionCode = tauriProperties.getProperty("tauri.android.versionCode", "1").toInt()
        versionName = tauriProperties.getProperty("tauri.android.versionName", "1.0")
    }
    buildTypes {
        getByName("debug") {
            manifestPlaceholders["usesCleartextTraffic"] = "true"
            isDebuggable = true
            isJniDebuggable = true
            isMinifyEnabled = false
        }
        getByName("release") {
            optimization {
               enable = true
            }
            proguardFiles(
                *fileTree(".") {
                  include("**/*.pro")
                  exclude("build/**")
                }.files.toTypedArray()
            )
        }
    }
    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_1_8
        targetCompatibility = JavaVersion.VERSION_1_8
    }
    packaging {
        // The program libraries (libdwx.so, which the launcher runs as a program) must be files on disk, not read from the APK.
        jniLibs.useLegacyPackaging = true
    }
    sourceSets {
        getByName("main") {
            // The engine's Java: SDL's (unchanged, third_party) and the game's activities (docs/architecture/android-launcher-bridge.md).
            java.srcDir(File(repoRoot, "android/src"))
            java.srcDir(File(repoRoot, "android/third_party/sdl"))
        }
    }
    buildFeatures {
        buildConfig = true
    }
}

kotlin {
    compilerOptions {
        jvmTarget = JvmTarget.JVM_1_8
    }
}

rust {
    rootDirRel = "../../../"
}

dependencies {
    implementation("androidx.webkit:webkit:1.14.0")
    implementation("androidx.appcompat:appcompat:1.7.1")
    implementation("androidx.activity:activity-ktx:1.10.1")
    implementation("com.google.android.material:material:1.12.0")
    implementation("androidx.lifecycle:lifecycle-process:2.10.0")
    testImplementation("junit:junit:4.13.2")
    androidTestImplementation("androidx.test.ext:junit:1.1.4")
    androidTestImplementation("androidx.test.espresso:espresso-core:3.5.0")
}

apply(from = file("tauri.build.gradle.kts"))
