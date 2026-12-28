CC ?= cc
CFLAGS ?= -std=c2x -O2 -Wall -Wextra -Wpedantic -Werror
BUILD ?= build
PROTO_ROOT ?= ../vMAR.Prototypes
PROTO_BUILD ?= build-img-f1
PROTO_ARCHIVE = $(PROTO_ROOT)/$(PROTO_BUILD)/libvmar_prototypes.a
CPPFLAGS ?= -Iinclude -I$(PROTO_ROOT)/include

.PHONY: all check
all: $(BUILD)/test_img_f1_features $(BUILD)/img3232_prototypes $(BUILD)/test_img_f2_pipeline $(BUILD)/img3232_experiment $(BUILD)/test_img_f3_pipeline $(BUILD)/img3232_decision_experiment $(BUILD)/test_img_f4_multires $(BUILD)/img_multires_prototypes $(BUILD)/img_f4_2_real_experiment $(BUILD)/img_f4_2_r2_experiment

$(BUILD):
	mkdir -p $(BUILD)

$(BUILD)/features3232.o: src/features3232.c include/vmar_image/features3232.h | $(BUILD)
	$(CC) $(CFLAGS) $(CPPFLAGS) -c $< -o $@

$(BUILD)/png3232.o: src/png3232.c include/vmar_image/png3232.h | $(BUILD)
	$(CC) $(CFLAGS) $(CPPFLAGS) -c $< -o $@

$(BUILD)/dataset3232.o: src/dataset3232.c include/vmar_image/dataset3232.h | $(BUILD)
	$(CC) $(CFLAGS) $(CPPFLAGS) -c $< -o $@

$(BUILD)/evaluation.o: src/evaluation.c include/vmar_image/evaluation.h | $(BUILD)
	$(CC) $(CFLAGS) $(CPPFLAGS) -c $< -o $@

$(BUILD)/decision3232.o: src/decision3232.c include/vmar_image/decision3232.h | $(BUILD)
	$(CC) $(CFLAGS) $(CPPFLAGS) -c $< -o $@

$(BUILD)/features_multi.o: src/features_multi.c include/vmar_image/multires.h | $(BUILD)
	$(CC) $(CFLAGS) $(CPPFLAGS) -c $< -o $@

$(BUILD)/png_multi.o: src/png_multi.c include/vmar_image/png_multi.h | $(BUILD)
	$(CC) $(CFLAGS) $(CPPFLAGS) -c $< -o $@

$(BUILD)/libvmar_image.a: $(BUILD)/features3232.o $(BUILD)/png3232.o $(BUILD)/dataset3232.o $(BUILD)/evaluation.o $(BUILD)/decision3232.o $(BUILD)/features_multi.o $(BUILD)/png_multi.o $(BUILD)/exploration.o $(BUILD)/persistence.o $(BUILD)/interpretation.o $(BUILD)/stream.o $(BUILD)/boundary_evidence.o $(BUILD)/boundary.o $(BUILD)/boundary_image.o $(BUILD)/boundary_r.o
	ar rcs $@ $^

$(PROTO_ARCHIVE):
	$(MAKE) -C $(PROTO_ROOT) BUILD=$(PROTO_BUILD) $(PROTO_BUILD)/libvmar_prototypes.a

$(BUILD)/test_img_f1_features: tests/test_features3232.c $(BUILD)/libvmar_image.a $(PROTO_ARCHIVE)
	$(CC) $(CFLAGS) $(CPPFLAGS) $< $(BUILD)/libvmar_image.a $(PROTO_ARCHIVE) -lm -lz -o $@

$(BUILD)/img3232_prototypes: examples/img3232_prototypes.c $(BUILD)/libvmar_image.a $(PROTO_ARCHIVE)
	$(CC) $(CFLAGS) $(CPPFLAGS) $< $(BUILD)/libvmar_image.a $(PROTO_ARCHIVE) -lm -lz -o $@

$(BUILD)/test_img_f2_pipeline: tests/test_img_f2_pipeline.c $(BUILD)/libvmar_image.a $(PROTO_ARCHIVE)
	$(CC) $(CFLAGS) $(CPPFLAGS) $< $(BUILD)/libvmar_image.a $(PROTO_ARCHIVE) -lm -lz -o $@

$(BUILD)/img3232_experiment: examples/img3232_experiment.c $(BUILD)/libvmar_image.a $(PROTO_ARCHIVE)
	$(CC) $(CFLAGS) $(CPPFLAGS) $< $(BUILD)/libvmar_image.a $(PROTO_ARCHIVE) -lm -lz -o $@

$(BUILD)/test_img_f3_pipeline: tests/test_img_f3_pipeline.c $(BUILD)/libvmar_image.a $(PROTO_ARCHIVE)
	$(CC) $(CFLAGS) $(CPPFLAGS) $< $(BUILD)/libvmar_image.a $(PROTO_ARCHIVE) -lm -lz -o $@

$(BUILD)/img3232_decision_experiment: examples/img3232_decision_experiment.c $(BUILD)/libvmar_image.a $(PROTO_ARCHIVE)
	$(CC) $(CFLAGS) $(CPPFLAGS) $< $(BUILD)/libvmar_image.a $(PROTO_ARCHIVE) -lm -lz -o $@

$(BUILD)/test_img_f4_multires: tests/test_img_f4_multires.c $(BUILD)/libvmar_image.a $(PROTO_ARCHIVE)
	$(CC) $(CFLAGS) $(CPPFLAGS) $< $(BUILD)/libvmar_image.a $(PROTO_ARCHIVE) -lm -lz -o $@

$(BUILD)/img_multires_prototypes: examples/img_multires_prototypes.c $(BUILD)/libvmar_image.a $(PROTO_ARCHIVE)
	$(CC) $(CFLAGS) $(CPPFLAGS) $< $(BUILD)/libvmar_image.a $(PROTO_ARCHIVE) -lm -lz -o $@

$(BUILD)/img_f4_2_real_experiment: examples/img_f4_2_real_experiment.c $(BUILD)/libvmar_image.a $(PROTO_ARCHIVE)
	$(CC) $(CFLAGS) $(CPPFLAGS) $< $(BUILD)/libvmar_image.a $(PROTO_ARCHIVE) -lm -lz -o $@

$(BUILD)/img_f4_2_r2_experiment: examples/img_f4_2_r2_experiment.c $(BUILD)/libvmar_image.a $(PROTO_ARCHIVE)
	$(CC) $(CFLAGS) $(CPPFLAGS) $< $(BUILD)/libvmar_image.a $(PROTO_ARCHIVE) -lm -lz -o $@

check: all
	$(BUILD)/test_img_f1_features
	$(BUILD)/img3232_prototypes
	$(BUILD)/test_img_f2_pipeline
	$(BUILD)/test_img_f3_pipeline
	$(BUILD)/test_img_f4_multires

# Optional R2-O candidate consumer, requires Prototypes 0.3.3.
$(BUILD)/img_f4_2_r2_o_experiment: examples/img_f4_2_r2_o_experiment.c $(BUILD)/libvmar_image.a $(PROTO_ARCHIVE)
	$(CC) $(CFLAGS) $(CPPFLAGS) $< $(BUILD)/libvmar_image.a $(PROTO_ARCHIVE) -lm -lz -o $@

.PHONY: r2o
r2o: $(BUILD)/img_f4_2_r2_o_experiment

$(BUILD)/emit_img_f4_2_r2_o3: tests/emit_img_f4_2_r2_o3.c $(BUILD)/libvmar_image.a $(PROTO_ARCHIVE)
	$(CC) $(CFLAGS) $(CPPFLAGS) $< $(BUILD)/libvmar_image.a $(PROTO_ARCHIVE) -lm -lz -o $@

.PHONY: r2o3
r2o3: $(BUILD)/emit_img_f4_2_r2_o3 $(BUILD)/img_f4_2_r2_o_experiment
	python3 reference/compare_img_f4_2_r2_o3.py $(BUILD)/emit_img_f4_2_r2_o3
	python3 scripts/test_img_f4_2_r2_o3.py --binary $(BUILD)/img_f4_2_r2_o_experiment

$(BUILD)/exploration.o: src/exploration.c include/vmar_image/exploration.h | $(BUILD)
	$(CC) $(CFLAGS) $(CPPFLAGS) -c $< -o $@

$(BUILD)/persistence.o: src/persistence.c include/vmar_image/persistence.h | $(BUILD)
	$(CC) $(CFLAGS) $(CPPFLAGS) -c $< -o $@

$(BUILD)/interpretation.o: src/interpretation.c include/vmar_image/interpretation.h | $(BUILD)
	$(CC) $(CFLAGS) $(CPPFLAGS) -c $< -o $@

# Boundary and stream are part of the core; the optional ADTR adapter uses CMake.
$(BUILD)/stream.o: src/stream.c include/vmar_image/stream.h | $(BUILD)
	$(CC) $(CFLAGS) $(CPPFLAGS) -c $< -o $@
$(BUILD)/boundary_evidence.o: src/boundary_evidence.c include/vmar_image/boundary_evidence.h | $(BUILD)
	$(CC) $(CFLAGS) $(CPPFLAGS) -c $< -o $@
$(BUILD)/boundary.o: src/boundary.c include/vmar_image/boundary.h | $(BUILD)
	$(CC) $(CFLAGS) $(CPPFLAGS) -c $< -o $@
$(BUILD)/boundary_image.o: src/boundary_image.c include/vmar_image/boundary.h | $(BUILD)
	$(CC) $(CFLAGS) $(CPPFLAGS) -c $< -o $@
$(BUILD)/boundary_r.o: src/boundary_r.c include/vmar_image/boundary.h | $(BUILD)
	$(CC) $(CFLAGS) $(CPPFLAGS) -c $< -o $@
