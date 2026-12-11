#!/bin/bash
# Run this once to download gradle-wrapper.jar
echo "Downloading gradle-wrapper.jar..."
curl -L "https://raw.githubusercontent.com/gradle/gradle/v8.1.1/gradle/wrapper/gradle-wrapper.jar" \
     -o gradle/wrapper/gradle-wrapper.jar
# Alternative: use gradle itself to generate the wrapper
# gradle wrapper --gradle-version 8.1.1
echo "Done. Now run: ./gradlew assembleDebug"
