#include <fcntl.h>
#include <linux/videodev2.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <unistd.h>

#define X(c) do { if ((c) < 0) { perror(#c); exit(1); } } while (0)
#define NB 4

static void sctl(int fd, uint32_t id, int v)
{
	struct v4l2_control c = { id, v };
	X(ioctl(fd, VIDIOC_S_CTRL, &c));
}

int main(int argc, char **argv)
{
	if (argc < 3)
		return fprintf(stderr, "usage: %s /dev/videoN /dev/v4l-subdevN\n", argv[0]), 2;
	int v = open(argv[1], O_RDWR), s = open(argv[2], O_RDWR);
	X(v); X(s);
	struct v4l2_format f = { .type = V4L2_BUF_TYPE_VIDEO_CAPTURE };
	X(ioctl(v, VIDIOC_G_FMT, &f));
	struct v4l2_requestbuffers rb = { .count = NB, .type = V4L2_BUF_TYPE_VIDEO_CAPTURE, .memory = V4L2_MEMORY_MMAP };
	X(ioctl(v, VIDIOC_REQBUFS, &rb));
	uint16_t *m[NB];
	for (unsigned i = 0; i < NB; i++) {
		struct v4l2_buffer b = { .index = i, .type = rb.type, .memory = rb.memory };
		X(ioctl(v, VIDIOC_QUERYBUF, &b));
		m[i] = mmap(0, b.length, PROT_READ, MAP_SHARED, v, b.m.offset);
		X(ioctl(v, VIDIOC_QBUF, &b));
	}
	sctl(s, V4L2_CID_ANALOGUE_GAIN, 16);
	sctl(s, V4L2_CID_EXPOSURE, 200);
	X(ioctl(v, VIDIOC_STREAMON, &rb.type));
	unsigned w = f.fmt.pix.width, h = f.fmt.pix.height, st = f.fmt.pix.bytesperline / 2;
	for (int n = 0; n < 40; n++) {
		struct v4l2_buffer b = { .type = rb.type, .memory = rb.memory };
		X(ioctl(v, VIDIOC_DQBUF, &b));
		uint64_t a = 0, k = 0;
		for (unsigned y = 0; y < h; y += 4)
			for (unsigned x = 0; x < w; x += 4, k++)
				a += m[b.index][y * st + x];
		printf("%2d seq=%u mean=%.2f%s\n", n, b.sequence, (double)a / k,
		       n == 12 ? "  <- exposure 200->2320" : n == 26 ? "  <- gain 16->248" : "");
		fflush(stdout);
		if (n == 12) sctl(s, V4L2_CID_EXPOSURE, 2320);
		if (n == 26) sctl(s, V4L2_CID_ANALOGUE_GAIN, 248);
		X(ioctl(v, VIDIOC_QBUF, &b));
	}
	return 0;
}
