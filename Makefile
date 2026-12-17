SHELL=/bin/bash
PYTHON?=python3
unexport SDKROOT
APP=build/Yap.app
BIN=$(APP)/Contents/MacOS/yap
TARGET=$(shell uname -m)-apple-macos26.0
CXX=clang++
FLAGS=-Isrc -Itests -std=c++23 -target $(TARGET) -O2 -Wall -Wextra -Werror=function-effects
ID?=$(shell if security find-identity -v -p codesigning | grep -q "Apple Development:"; then echo "Apple Development"; else echo "-"; fi)
.PHONY: app check verify test run install shots replay parakeet parakeet-check
app: build/yap build/Wave.metallib assets/Cassette.png assets/Board.png assets/Margin.png assets/Info.plist assets/audio.plist
	mkdir -p "$(APP)/Contents/MacOS" "$(APP)/Contents/Resources"
	cp build/yap "$(BIN)"
	cp assets/Wave.metal build/Wave.metallib assets/Cassette.png assets/Board.png assets/Margin.png "$(APP)/Contents/Resources/"
	cp assets/Info.plist "$(APP)/Contents/"
	"$(BIN)" --bake "$(APP)/Contents/Resources"
	"$(BIN)" --icon build/Yap.iconset
	iconutil -c icns -o "$(APP)/Contents/Resources/Yap.icns" build/Yap.iconset
	codesign --force -s "$(ID)" --options runtime --entitlements assets/audio.plist "$(APP)"
	codesign --verify --strict "$(APP)"
build:
	mkdir -p build
build/Wave.metallib: assets/Wave.metal | build
	xcrun --sdk macosx metal -mmacosx-version-min=26.0 -std=metal4.0 -o $@ $<
build/speech.o: src/speech.swift src/speech.h | build
	swiftc -target $(TARGET) -parse-as-library -import-objc-header src/speech.h -O -c $< -o $@
HOST=src/main.mm src/recovery.hpp src/recovery_ui.hpp src/diagnostics.hpp tests/recovery_test.hpp tests/switch_test.hpp src/voice.hpp src/voice_host.hpp tests/voice_test.hpp src/dictionary_host.hpp tests/dictionary_test.hpp tests/edit_test.hpp src/option.hpp src/option_host.hpp src/cursor.hpp src/deliver.hpp src/local.hpp src/parakeet.hpp src/limits.hpp src/ingress.hpp src/capture.hpp src/follow.hpp tests/profile.hpp src/optics.hpp src/segments.hpp tests/pacing_test.hpp tests/delivery_test.hpp src/motion.hpp src/scope.hpp src/speech.h src/engine.hpp src/deck.hpp src/tape.hpp src/dictionary.hpp src/fusion.hpp src/gate.hpp
build/main.o: $(HOST) | build
	$(CXX) $(FLAGS) -fobjc-arc -c $< -o $@
LINK=swiftc -target $(TARGET) -O $^ -lc++ -framework MetalKit -framework Metal -framework QuartzCore -framework AppKit -framework AVFoundation -framework Carbon -framework ApplicationServices -framework Security -framework LocalAuthentication -framework CoreML -framework Accelerate $(EXTRA_FRAMEWORKS) -o $@
build/yap: build/main.o build/speech.o
	$(LINK)
build/follow.o: tests/follow_test.mm $(HOST) | build
	$(CXX) $(FLAGS) -fobjc-arc -c $< -o $@
build/follow: build/follow.o build/speech.o
	$(LINK)
.PHONY: follow-check
follow-check: build/follow
	bash tests/follow-check.sh "$<"
check: pcm-check tests/tests.cpp tests/switch_test.hpp src/voice.hpp src/option.hpp src/limits.hpp src/ingress.hpp src/motion.hpp src/engine.hpp src/tape.hpp src/dictionary.hpp src/fusion.hpp src/gate.hpp | build
	$(CXX) $(FLAGS) -g -fsanitize=address,undefined tests/tests.cpp -o build/test
	build/test
	$(PYTHON) -B tools/test_parakeet.py
verify:
	sh tests/verify.sh
test: check verify delivery-faults hostcheck replay shots recovery-check
.PHONY: race-check
race-check: tests/race.cpp tests/race.sh src/ingress.hpp src/limits.hpp
	CXX="$(CXX)" bash tests/race.sh
.PHONY: delivery-faults
build/faults: tests/delivery_fault.mm src/deliver.hpp src/cursor.hpp src/gate.hpp | build
	$(CXX) $(FLAGS) -fobjc-arc -Werror $< -framework Foundation -o $@
delivery-faults: build/faults
	! nm -u "$<" | grep -E '_CGEvent|_AXUI|_AXIsProcess|_NSPasteboard'
	"$<"
install: app
	@test ! -e "/Applications/Yap.app" || { echo "An app named Yap is already installed. Build with make app or launch with make run."; exit 1; }
	ditto "$(APP)" "/Applications/Yap.app"
	codesign --verify --strict "/Applications/Yap.app"
run: app
	open "$(APP)"
shots: app
	mkdir -p build/shots
	"$(BIN)" --shots build/shots
replay: app
	sh tests/replay.sh "$(BIN)"
.PHONY: hostcheck film voices
hostcheck: app
	mkdir -p build/shots
	"$(BIN)" --hostcheck
film: app
	sh tests/replay.sh "$(BIN)" film

voices: replay
	VOICE=Karen RATE=180 sh tests/replay.sh "$(BIN)"
	VOICE=Daniel RATE=140 sh tests/replay.sh "$(BIN)"
	VOICE=Samantha RATE=220 sh tests/replay.sh "$(BIN)"

IDLE_SECONDS?=90
.PHONY: idle
build/idle: tests/idle.mm | build
	$(CXX) $(FLAGS) -fobjc-arc $< -framework AppKit -o $@
idle: build/idle
	"$<" "$(IDLE_SECONDS)"

.PHONY: delivery
delivery: app
	"$(BIN)" --delivery

.PHONY: pacing
pacing: app
	bash tests/pacing.sh "$(BIN)"

.PHONY: gui-check
gui-check:
	sh tests/gui-check.sh "/Applications/Yap.app"

.PHONY: quality
build/quality.o: tests/quality.mm src/voice.hpp src/local.hpp src/parakeet.hpp src/limits.hpp src/speech.h src/engine.hpp src/gate.hpp src/tape.hpp src/dictionary.hpp src/fusion.hpp | build
	$(CXX) $(FLAGS) -fobjc-arc -c $< -o $@
build/quality: build/quality.o build/speech.o
	swiftc -target $(TARGET) -O $^ -lc++ -framework QuartzCore -framework AVFoundation -framework CoreML -framework Accelerate -o $@
quality: build/quality
	bash tests/quality.sh "$<"

.PHONY: stability native-check
build/stability: tests/stability.mm src/parakeet.hpp src/limits.hpp | build
	$(CXX) $(FLAGS) -fobjc-arc -framework CoreML -framework Accelerate -framework Foundation $< -o $@
stability: build/stability
	bash tests/stability.sh "$<"
native-check: app build/quality stability
	@mkdir -p build/shots
	@set -eu; work=$$(mktemp -d); trap 'test ! -f "$$work/voice.aiff" || unlink "$$work/voice.aiff"; rmdir "$$work"' EXIT; \
	  say -v Samantha -r 185 -o "$$work/voice.aiff" 'Actually, that sounds pretty good to me.'; \
	  YAP_NATIVE_TEST=1 "$(BIN)" --voice-pair "$$work/voice.aiff"
	YAP_NATIVE_TEST=1 sh tests/replay.sh "$(BIN)"
	YAP_NATIVE_TEST=1 bash tests/quality.sh build/quality

.PHONY: costs
costs: app
	"$(BIN)" --costs

.PHONY: summon
summon: app
	"$(BIN)" --summon

.PHONY: latency
latency: app
	bash tests/latency.sh "$(CURDIR)/$(APP)"

.PHONY: spoken-latency
spoken-latency: app
	bash tests/spoken-latency.sh "$(CURDIR)/$(APP)" apple
	bash tests/spoken-latency.sh "$(CURDIR)/$(APP)" native

.PHONY: visible
build/visible.o: tests/visible.mm $(HOST) | build
	$(CXX) $(FLAGS) -fobjc-arc -c $< -o $@
build/display-test: EXTRA_FRAMEWORKS=-framework ScreenCaptureKit -framework CoreMedia -framework CoreVideo
build/display-test: build/visible.o build/speech.o
	$(LINK)
visible: app build/display-test
	cp "$(APP)/Contents/Resources/Deck.lzfse" build/
	build/display-test
	YAP_TEST_DISMISS=1 build/display-test
	@status=0; YAP_TEST_SPLIT=1 build/display-test || status=$$?; test $$status = 17 && echo "Rejected partial opening"
	@status=0; YAP_TEST_RETURN=1 build/display-test || status=$$?; test $$status = 18 && echo "Rejected second appearance"
	@status=0; YAP_STALE_FRAME=1 build/display-test || status=$$?; test $$status = 9 && echo "Rejected stale opening"
	@status=0; YAP_TEST_FREEZE=1 build/display-test || status=$$?; test $$status = 22 && echo "Rejected frozen draw"
	@status=0; YAP_TEST_DAMAGE=1 build/display-test || status=$$?; test $$status = 23 && echo "Detected unreadable draw"
	@status=0; YAP_TEST_UNDER_PREFIX=1 build/display-test || status=$$?; test $$status = 25 && echo "Rejected early shadow"
	@status=0; YAP_TEST_UNDER_MISS=1 build/display-test || status=$$?; test $$status = 26 && echo "Rejected missing shadow"

parakeet: tools/parakeet.json tools/parakeet.py
	$(PYTHON) -B tools/parakeet.py
parakeet-check: tools/parakeet.json tools/parakeet.py
	$(PYTHON) -B tools/parakeet.py --check
.PHONY: web-check
build/web.o: tests/web_test.mm $(HOST) | build
	$(CXX) $(FLAGS) -fobjc-arc -c $< -o $@
build/web-test: EXTRA_FRAMEWORKS=-framework WebKit
build/web-test: build/web.o build/speech.o
	$(LINK)
web-check: app build/web-test
	cp "$(APP)/Contents/Resources/Deck.lzfse" build/
	build/web-test

.PHONY: resumption
build/resumption: tests/resumption.mm src/voice.hpp src/parakeet.hpp src/limits.hpp src/tape.hpp src/dictionary.hpp src/fusion.hpp src/gate.hpp | build
	$(CXX) $(FLAGS) -I. -fobjc-arc -framework CoreML -framework Accelerate -framework Foundation $< -o $@
resumption: build/resumption
	bash tests/resumption.sh "$<"

.PHONY: pcm-check
build/pcm-test: tests/pcm_test.mm src/speech.h | build
	$(CXX) $(FLAGS) -fobjc-arc -Werror $< -framework Foundation -framework AVFoundation -o $@
pcm-check: build/pcm-test
	"$<"

build/composer.o: tests/composer_test.mm $(HOST) | build
	$(CXX) $(FLAGS) -fobjc-arc -c $< -o $@
build/composer: build/composer.o build/speech.o
	$(LINK)

.PHONY: composer-check
composer-check: app build/composer
	test -x "$(ELECTRON)"
	cp "$(APP)/Contents/Resources/Deck.lzfse" build/
	@set -eu; dir=$$(mktemp -d); trap 'rm -rf "$$dir"' EXIT; \
	ELECTRON="$(ELECTRON)" PROFILE="$$dir/quick" QUICK=1 build/composer; \
	ELECTRON="$(ELECTRON)" PROFILE="$$dir/normal" build/composer

.PHONY: composer-versions
composer-versions:
	@test -x "$(ELECTRON40)" && test -x "$(ELECTRON45)"
	$(MAKE) composer-check ELECTRON="$(ELECTRON40)"
	$(MAKE) composer-check ELECTRON="$(ELECTRON45)"

.PHONY: recovery-check
recovery-check: app
	sh tests/recovery-check.sh "$(BIN)"

SPARKLE=build/shipping/sparkle
DIST=build/shipping
UPDATE_FLAGS=-F$(SPARKLE) -DYAP_SPARKLE=1 -fobjc-arc
UPDATE_LINK=-F$(SPARKLE) -framework Sparkle -Xlinker -rpath -Xlinker @executable_path/../Frameworks -Xlinker -dead_strip
.PHONY: sparkle release-binaries
sparkle: | build
	$(PYTHON) -B release/deps.py
$(DIST)/release.o: $(HOST) src/updates.hpp release/deps.py Makefile | sparkle
	$(CXX) $(FLAGS) $(UPDATE_FLAGS) -DYAP_DISTRIBUTION=1 -c $< -o $@
$(DIST)/yap: EXTRA_FRAMEWORKS=$(UPDATE_LINK)
$(DIST)/yap: $(DIST)/release.o build/speech.o
	$(LINK)
release-binaries: app $(DIST)/yap
$(DIST)/probe.o: tests/updates.mm $(HOST) src/updates.hpp release/deps.py Makefile | sparkle
	$(CXX) $(FLAGS) $(UPDATE_FLAGS) -c $< -o $@
$(DIST)/probe: EXTRA_FRAMEWORKS=$(UPDATE_LINK)
$(DIST)/probe: $(DIST)/probe.o build/speech.o
	$(LINK)

.PHONY: release draft verify-release update-rehearsal draft-check
release draft:
	$(PYTHON) -B release/ship.py $@
verify-release:
	$(PYTHON) -B release/ship.py verify
update-rehearsal:
	$(PYTHON) -B release/ship.py rehearse
draft-check:
	$(PYTHON) -B release/github.py check
