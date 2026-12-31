plugins {
    id("com.android.application") version "8.9.3" apply false
    id("org.jetbrains.kotlin.android") version "2.1.21" apply false
}

subprojects {
    tasks.withType<Test>().configureEach {
        providers.environmentVariable("NOPEN_ROBOLECTRIC_DIR").orNull?.let { directory ->
            systemProperty("robolectric.offline", "true")
            systemProperty("robolectric.dependency.dir", directory)
        }
    }
}
