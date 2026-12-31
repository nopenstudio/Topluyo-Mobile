plugins {
    id("com.android.application")
    id("org.jetbrains.kotlin.android")
}

val nativeToolchainReady = rootProject.file(".native-deps/engine/android/CMakeLists.txt").isFile &&
    rootProject.file(".native-deps/nopenscript/Runtime/CMakeLists.txt").isFile &&
    rootProject.file(".native-deps/nopenos/api/v1/include/nopen_os_api1.h").isFile &&
    rootProject.file(".native-deps/freetype/CMakeLists.txt").isFile

android {
    namespace = "studio.nopen.topluyo"
    compileSdk = 35

    defaultConfig {
        applicationId = "studio.nopen.topluyo"
        minSdk = 26
        targetSdk = 35
        versionCode = 2
        versionName = "0.2.0-alpha"

        if (nativeToolchainReady) {
            ndk { abiFilters += setOf("arm64-v8a", "x86_64") }
            externalNativeBuild.cmake {
                targets += setOf("topluyo_jni", "nopen_runtime")
                arguments += "-DANDROID_SUPPORT_FLEXIBLE_PAGE_SIZES=ON"
            }
        }
    }

    if (nativeToolchainReady) {
        ndkVersion = providers.gradleProperty("nopen.ndkVersion").orElse("27.2.12479018").get()
        externalNativeBuild.cmake {
            path = file("src/main/cpp/CMakeLists.txt")
            version = "3.22.1"
        }
    }

    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }

    testOptions.unitTests {
        isIncludeAndroidResources = true
        all {
            it.systemProperty("robolectric.dependency.repo.url", "https://repo.maven.apache.org/maven2")
        }
    }

    lint {
        warningsAsErrors = true
        disable += setOf("AndroidGradlePluginVersion", "GradleDependency", "OldTargetApi")
    }
}

kotlin {
    jvmToolchain(17)
}

val stageTopluyoBundle by tasks.registering(Copy::class) {
    val buildDirRoot = rootProject.file("../build")
    from(buildDirRoot) {
        include(
            "Topluyo.app",
            "arayüz.nbl",
            "bildirim.nbl",
            "tema-motoru.nbl",
            "topluyo-ileti.nbl",
            "topluyo-istemci.nbl",
            "topluyo-canlı.nbl",
            "topluyo-önizleme.nbl",
        )
    }
    into(layout.buildDirectory.dir("generated/topluyo-assets/topluyo"))
}

val stageFreeTypeNotice by tasks.registering(Copy::class) {
    from(rootProject.file(".native-deps/freetype/docs/FTL.TXT"))
    into(layout.buildDirectory.dir("generated/topluyo-assets/licenses"))
    rename { "FreeType.txt" }
}

android.sourceSets["main"].assets.srcDir(layout.buildDirectory.dir("generated/topluyo-assets"))

tasks.named("preBuild") {
    dependsOn(stageTopluyoBundle)
    if (nativeToolchainReady) {
        dependsOn(stageFreeTypeNotice)
    }
}

dependencies {
    implementation("androidx.activity:activity-ktx:1.10.1")
    implementation("androidx.core:core-ktx:1.15.0")
    testImplementation("junit:junit:4.13.2")
    testImplementation("org.robolectric:robolectric:4.15.1")
    testImplementation("org.json:json:20250107")
}
