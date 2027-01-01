# Build phase: the phone screens, the standard library and Studio's Python package into the app bundle. Both come
# from studio/ in this checkout, so there is no second copy to keep in step.
set -e
FRAMEWORK=Vendor/py/Python.xcframework
[ -d "$PROJECT_DIR/$FRAMEWORK" ] || { echo "error: run ios/Scripts/fetch_python.sh first"; exit 1; }
PHONE="$PROJECT_DIR/../studio/ui/dist-phone"
[ -f "$PHONE/phone.html" ] || { echo "error: run 'npm run build:phone' in studio/ui first"; exit 1; }
rsync -a --delete "$PHONE/" "$CODESIGNING_FOLDER_PATH/phone/"
APP="$CODESIGNING_FOLDER_PATH/app"
mkdir -p "$APP"
rsync -a --delete --exclude '__pycache__' --exclude '/ui' --exclude '/web' \
    "$PROJECT_DIR/../studio/waveod_studio/" "$APP/waveod_studio/"
cp "$PROJECT_DIR/Python/main.py" "$APP/main.py"
cp "$PROJECT_DIR/Spike/spike.py" "$APP/spike.py"
. "$PROJECT_DIR/$FRAMEWORK/build/utils.sh"
install_python "$FRAMEWORK"
# what the app never imports: Python's own tests, the desktop toolkits, the installer
for lib in "$CODESIGNING_FOLDER_PATH"/python/lib/python3.*; do
    rm -rf "$lib/test" "$lib/idlelib" "$lib/tkinter" "$lib/turtledemo" "$lib/ensurepip" "$lib"/config-*
done
rm -rf "$CODESIGNING_FOLDER_PATH"/Frameworks/_test*.framework "$CODESIGNING_FOLDER_PATH"/Frameworks/_ctypes_test.framework \
    "$CODESIGNING_FOLDER_PATH"/Frameworks/xx*.framework "$CODESIGNING_FOLDER_PATH"/Frameworks/_xx*.framework
