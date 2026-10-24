// Copyright (c) 2026, Peter Fors
// SPDX-License-Identifier: MIT

#define MKGUI_SPINNER_SPEED 1.0
#define MKGUI_SPINNER_ARC   230

// [=]===^=[ iatan2_deg10 ]=========================================[=]
static int32_t iatan2_deg10(int32_t y, int32_t x) {
	if(x == 0 && y == 0) {
		return 0;
	}
	int32_t ax = x < 0 ? -x : x;
	int32_t ay = y < 0 ? -y : y;
	int32_t mn = ax < ay ? ax : ay;
	int32_t mx = ax > ay ? ax : ay;
	int32_t a = (int32_t)((int64_t)mn * 450 / (mx + 1));
	if(ay > ax) {
		a = 900 - a;
	}

	if(x < 0) {
		a = 1800 - a;
	}

	if(y > 0) {
		a = 3600 - a;
	}

	if(a < 0) {
		a += 3600;
	}

	if(a >= 3600) {
		a -= 3600;
	}
	return a;
}

// [=]===^=[ isqrt_u32 ]============================================[=]
static uint32_t isqrt_u32(uint32_t n) {
	return (uint32_t)sqrt((double)n);

}

// [=]===^=[ spinner_angle_cut ]===================================[=]
// NOTE(peter): Invert iatan2_deg10's integer octants, including its radius-dependent +1 bias.
static int32_t spinner_angle_cut(int32_t dy, int32_t angle, int32_t radius) {
	if(angle <= 0) {
		return radius + 1;

	} else if(angle <= 450) {
		return dy * 450 / angle;

	} else if(angle <= 900) {
		int32_t cut = ((901 - angle) * (dy + 1) + 449) / 450;

		return cut < dy ? cut : dy;

	} else if(angle <= 1350) {
		int32_t cut = 1 - ((angle - 900) * (dy + 1) + 449) / 450;

		return cut > 1 - dy ? cut : 1 - dy;

	} else if(angle <= 1800) {
		return 1 - dy * 450 / (1801 - angle);

	} else {
		return -radius;

	}
}

// [=]===^=[ render_spinner ]=======================================[=]
static void render_spinner(struct mkgui_window *win, uint32_t idx) {
	__attribute__((cleanup(font_scope_leave)))
	struct mkgui_font_scope font_scope = font_scope_enter(win, &win->widgets[idx]);
	int32_t rx = win->rects[idx].x;
	int32_t ry = win->rects[idx].y;
	int32_t rw = win->rects[idx].w;
	int32_t rh = win->rects[idx].h;
	int32_t size = rw < rh ? rw : rh;
	int32_t outer_r = size / 2 - 1;

	if(outer_r < 4) {
		outer_r = 4;

	}

	int32_t inner_r = outer_r * 6 / 10;
	int32_t cx = rx + rw / 2;
	int32_t cy = ry + rh / 2;
	double phase = win->anim_time * MKGUI_SPINNER_SPEED;

	phase -= (double)(int32_t)phase;

	int32_t ang_start = (int32_t)(phase * 3600.0) % 3600;
	int32_t ang_end = (ang_start + MKGUI_SPINNER_ARC * 10) % 3600;
	int32_t outer_sq = outer_r * outer_r;
	int32_t inner_sq = inner_r * inner_r;
	int32_t or_inner_sq = (outer_r - 1) * (outer_r - 1);
	int32_t ir_outer_sq = (inner_r + 1) * (inner_r + 1);
	int32_t outer_aa = outer_sq - or_inner_sq;
	int32_t inner_aa = ir_outer_sq - inner_sq;
	int32_t dy0 = -outer_r;
	int32_t dy1 = outer_r;
	int32_t dx0 = -outer_r;
	int32_t dx1 = outer_r;

	if(cy + dy0 < 0) {
		dy0 = -cy;

	}

	if(cy + dy1 >= win->win_h) {
		dy1 = win->win_h - 1 - cy;

	}

	if(cx + dx0 < 0) {
		dx0 = -cx;

	}

	if(cx + dx1 >= win->win_w) {
		dx1 = win->win_w - 1 - cx;

	}

	if(cy + dy0 < render_clip_y1) {
		dy0 = render_clip_y1 - cy;

	}

	if(cy + dy1 >= render_clip_y2) {
		dy1 = render_clip_y2 - 1 - cy;

	}

	if(cx + dx0 < render_clip_x1) {
		dx0 = render_clip_x1 - cx;

	}

	if(cx + dx1 >= render_clip_x2) {
		dx1 = render_clip_x2 - 1 - cx;

	}

	uint32_t accent = win->theme.accent;

	for(int32_t dy = dy0; dy <= dy1; ++dy) {
		int32_t dy2 = dy * dy;
		int32_t x_out = (int32_t)isqrt_u32((uint32_t)(outer_sq - dy2));
		int32_t rem_in = inner_sq - dy2;
		int32_t x_in = 0;
		int32_t arc_left[2] = { -outer_r, outer_r + 1 };
		int32_t arc_right[2] = { outer_r + 1, outer_r + 1 };

		if(rem_in > 0) {
			int32_t root = (int32_t)isqrt_u32((uint32_t)rem_in);

			x_in = root + (root * root < rem_in);

		}

		if(dy > 0) {
			int32_t start = spinner_angle_cut(dy, ang_start, outer_r);
			int32_t end = spinner_angle_cut(dy, ang_end, outer_r);

			if(ang_start < ang_end) {
				arc_left[0] = end;
				arc_right[0] = start;

			} else {
				arc_right[0] = start;
				arc_left[1] = end;

			}
		} else if(dy < 0) {
			int32_t start = spinner_angle_cut(-dy, 3601 - ang_start, outer_r);
			int32_t end = spinner_angle_cut(-dy, 3601 - ang_end, outer_r);

			if(ang_start == 0) { // NOTE(peter): iatan2_deg10 wraps the upper-right tail to zero when dx >= -dy * 450.
				arc_right[0] = end;
				arc_left[1] = spinner_angle_cut(-dy, 1, outer_r);

			} else if(ang_end == 0) {
				arc_left[0] = start;
				arc_right[0] = spinner_angle_cut(-dy, 1, outer_r);

			} else if(ang_start < ang_end) {
				arc_left[0] = start;
				arc_right[0] = end;

			} else {
				arc_right[0] = end;
				arc_left[1] = start;

			}
		} else {
			int32_t diff = 1800 - ang_start;

			if(diff < 0) {
				diff += 3600;

			}

			arc_right[0] = diff < MKGUI_SPINNER_ARC * 10 ? 0 : -outer_r;
			arc_left[1] = ang_start == 0 || 3600 - ang_start < MKGUI_SPINNER_ARC * 10 ? 0 : outer_r + 1;

		}

		for(uint32_t pass = 0; pass < 2; ++pass) {
			int32_t left = pass == 0 ? -x_out : x_in;
			int32_t right = pass == 0 ? -x_in : x_out;

			if(pass == 0 && x_in == 0) {
				right = -1;

			}

			if(left < dx0) {
				left = dx0;

			}

			if(right > dx1) {
				right = dx1;

			}

			for(uint32_t arc = 0; arc < 2; ++arc) {
				int32_t first = left > arc_left[arc] ? left : arc_left[arc];
				int32_t last = right < arc_right[arc] - 1 ? right : arc_right[arc] - 1;

				if(first > last) {
					continue;

				}

				for(uint32_t edge = 0; edge < 2; ++edge) {
					int32_t dx = edge == 0 ? first : last;
					int32_t step = edge == 0 ? 1 : -1;
					int32_t d2 = dx * dx + dy2;
					int32_t d2_step = 2 * dx * step + 1;

					while(first <= last && (d2 > or_inner_sq || d2 < ir_outer_sq)) {
						uint32_t alpha;

						if(d2 > or_inner_sq) {
							alpha = (uint32_t)((outer_sq - d2) * 255 / outer_aa);

						} else {
							alpha = (uint32_t)((d2 - inner_sq) * 255 / inner_aa);

						}

						if(alpha > 0) {
#ifdef MKWIN_OPENGL
							if(gpu_active && win->pixels == gpu_active->surface->pixels) {
								gpu_quad(cx + dx, cy + dy, 1, 1, accent, (uint8_t)alpha, 0, 0, 0, 0, 0, 0, 0, NULL, render_clip_x1, render_clip_y1, render_clip_x2, render_clip_y2);

							} else {
#endif
								size_t pixel = (size_t)(cy + dy) * (size_t)win->win_w + (size_t)(cx + dx);

								win->pixels[pixel] = blend_pixel(win->pixels[pixel], accent, (uint8_t)alpha);
#ifdef MKWIN_OPENGL
							}
#endif

						}

						dx += step;
						d2 += d2_step;
						d2_step += 2;

						if(edge == 0) {
							++first;

						} else {
							--last;

						}
					}
				}

				if(first <= last) {
					draw_hline(win->pixels, win->win_w, win->win_h, cx + first, cy + dy, last - first + 1, accent);

				}
			}
		}
	}
}
