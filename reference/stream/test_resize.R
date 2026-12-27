# R .C consumer, run with VMAR_IMAGE_LIBRARY pointing to installed shared library.
lib <- Sys.getenv("VMAR_IMAGE_LIBRARY")
stopifnot(nzchar(lib), file.exists(lib))
dyn.load(lib)
pixels <- as.raw(c(255, 0, 0, 0, 255, 0))
z <- .C("vmar_image_resize_rgb8_bridge", pixels, as.integer(2), as.integer(1),
        as.integer(6), as.integer(6), as.integer(16), as.integer(1),
        out=double(16*16*3), as.integer(16*16*3), status=integer(1))
stopifnot(z$status == 0L, abs(z$out[1]-1)<1e-12, z$out[2]==0,
          abs(z$out[16*3-1]-1)<1e-12)
cat("R resize bridge PASS\n")
