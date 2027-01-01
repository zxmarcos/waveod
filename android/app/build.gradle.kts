plugins {
    id("com.android.application")
    id("com.chaquo.python")
}

android {
    namespace = "io.github.mattlalumiere.waveod"
    compileSdk = 36

    defaultConfig {
        applicationId = "io.github.mattlalumiere.waveod"
        minSdk = 24
        targetSdk = 36
        versionCode = 1
        versionName = "0.1.0"
        ndk {
            // arm64 for phones, x86_64 for emulators on Intel computers
            abiFilters += listOf("arm64-v8a", "x86_64")
        }
    }

    // the phone and tablet screens, built from studio/ui (npm run build:phone): taken as they are, no copy here
    sourceSets {
        getByName("main") {
            assets.directories.add("../../studio/ui/dist-phone")
        }
    }

    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }
}

chaquopy {
    defaultConfig {
        version = "3.15"
    }
    sourceSets {
        getByName("main") {
            // Studio's core straight from the repository: there is no copy to fall out of step.
            // include and exclude apply to every source folder here, src/main/python among them.
            srcDir("../../studio")
            include("waveod_studio/**", "android_host.py")
            exclude("**/__pycache__/**", "waveod_studio/web/**")
        }
    }
}

dependencies {
    implementation("androidx.webkit:webkit:1.18.0")
}

// without the screens the app would install and show nothing
tasks.named("preBuild") {
    val page = layout.projectDirectory.file("../../studio/ui/dist-phone/phone.html").asFile
    doFirst {
        check(page.isFile) { "Build the screens first: (cd studio/ui && npm ci && npm run build:phone)" }
    }
}
