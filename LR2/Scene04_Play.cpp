#include "Scene04_Play.h"

#include <math.h>

#include <chrono>

#include "Engine.h"
#include "LR2.h"
#include "Scene02_Songselect.h"
#include "Scene08_Lunaris.h"
#include "filesystem.h"

#define pi 3.1415926525
#define pi2 6.2831853
#define pi_half 1.570796

#ifndef _WIN32
#include <iostream>
#define GetMainWindowHandle() nullptr
static void MessageBoxA(const char*,const char* title,const char*desc,const char*)
{
	std::cout << "\n" << title << "\n\n" << desc << "\n" << std::flush;
}
#endif // _WIN32

// Active only when song-select lift option is on. Lane height prefers skin LIFT slider
// range (op2) so notes move 1:1 with the lift cover graphic; falls back to note DST y.
float GetLiftOffsetY(const skstruct &sk, const CONFIG_PLAY &cfg, int player) {
	const int cfgPlayer = (cfg.battle == OPTION_BATTLE_BATTLE) ? player : PLAYER_1;
	if (!cfg.lift[cfgPlayer]) return 0.f;
	const int liftv = cfg.liftv[cfgPlayer];
	if (liftv <= 0) return 0.f;

	const int liftType = (player == PLAYER_1) ? 27 : 28;
	int laneH = 0;
	for (int i = 0; i < sk.otherObject[2].srcSize; i++) {
		if (sk.otherObject[2].src[i].op3 == liftType && sk.otherObject[2].src[i].op2 > 0) {
			laneH = sk.otherObject[2].src[i].op2;
			break;
		}
	}
	if (laneH <= 0) {
		const int noteKey = (player == PLAYER_1) ? 1 : 11;
		if (sk.dst_NOTE[noteKey].dstCount > 0 && sk.dst_NOTE[noteKey].draw != nullptr) {
			laneH = (int)fabs(sk.dst_NOTE[noteKey].draw->y);
		}
	}
	if (laneH <= 0) laneH = 480;
	return -(float)(liftv * laneH) / 100.f;
}

// Also see GetBestClearedGauge
static int PerformGAS(const gameplay& gameplay, int playerIdx, const CONFIG_PLAY& cfg) {
	const PLAYERSTATUS& player = gameplay.player[playerIdx];
	if (gameplay.isAutoplay) return player.gaugeType;
	if (playerIdx == PLAYER_2 && gameplay.ghostBattle) return player.gaugeType;
	if (cfg.gaugeType[playerIdx] == OPTION_GAUGE_GATTACK) return OPTION_GAUGE_GATTACK;
	constexpr std::array<int, 5> gaugeArr({ OPTION_GAUGE_PATTACK, OPTION_GAUGE_DEATH, OPTION_GAUGE_HARD, OPTION_GAUGE_GROOVE, OPTION_GAUGE_EASY });
	unsigned int i = 0;
	for (; i < gaugeArr.size(); i++)
		if (gaugeArr[i] == cfg.gaugeType[playerIdx])
			break;
	// Courses (COURSE/NONSTOP/class) clear on >=2% for all gauges; only single-song groove/easy need 80%.
	auto is_gauge_alive = [isCourse = gameplay.isCourse](int gaugeIdx, double hp) {
		switch (gaugeIdx) {
		case OPTION_GAUGE_GROOVE:
		case OPTION_GAUGE_EASY:
			return hp >= (isCourse ? 2. : 80.);
		default: return hp >= 2.;
		}
	};
	for (; i < gaugeArr.size(); i++)
		if (is_gauge_alive(gaugeArr[i], player.HP[gaugeArr[i]]))
			return gaugeArr[i];
	if (gameplay.courseType == 2) return OPTION_GAUGE_GROOVE;
	return OPTION_GAUGE_EASY;
}

int ApplyJudgeNote(int judge, game *g, int _player, int lane, Timer *T, char isReplay) {

	if (g->gameplay.replay.status == 2) return 0; //playing replay
	if (g->gameplay.replay.status == 1 && isReplay == 0) { //recording replay, not playing replay??
		AddReplayData(&g->gameplay.replay, GetTimeLapse(41, &g->timer1), _player * 2 + (lane >= 10) + 210, judge);
	}

	auto& player = g->gameplay.player[_player];
	if (g->gameplay.isAutoplay == 0 && !g->config.play.m_isLunaris && g->gameplay.replay.status != 2) {

		switch (judge) {
			case 0: 
				g->gameplay.playerstat.poor++;
				break;
			case 1:
				g->gameplay.playerstat.poor++;
				break;
			case 2:
				g->gameplay.playerstat.bad++;
				break;
			case 3:
				g->gameplay.playerstat.good++;
				break;
			case 4:
				g->gameplay.playerstat.great++;
				break;
			case 5:
				g->gameplay.playerstat.perfect++;
				break;
		}
		if (judge > 2) {
			g->gameplay.playerstat.combo++;
			if (g->gameplay.playerstat.combo > g->gameplay.playerstat.maxcombo)
				g->gameplay.playerstat.maxcombo = g->gameplay.playerstat.combo;
		}
		if (judge == 2 || judge == 1) {
			g->gameplay.playerstat.combo = 0;
		}
	}

	if (!(0 <= judge && judge <= 5)) return 0;

	if (judge >= 1) {
		if (_player == 0) {
			if(isReplay == 0) g->gameplay.p1Score.AddJudgeQueue(judge);
			if (g->gameplay.ghostBattle == 0 && g->gameplay.isAutoplay == 0 && g->config.play.battle != OPTION_BATTLE_BATTLE) {
				while (g->gameplay.highScore.DealJudgeFromQueue() == 0) {}
				while (g->gameplay.targetScore.DealJudgeFromQueue() == 0) {}

				if (g->gameplay.targetType == 1) {
					g->gameplay.highScore.SetScore(&g->gameplay.player[PLAYER_2], 0);
				}
				else if (g->gameplay.targetType == 2){
					g->gameplay.targetScore.SetScore(&g->gameplay.player[PLAYER_2], 0);
				}
			}

		}
		player.note_current++ ;
		player.note_current2++ ;
		if (player.note_current == player.totalnotes) SetTimeLapse(143 + _player, T); //final note timer

	}
	else {
		if (judge == 0) {
			if (isReplay == 0 && _player == 0) g->gameplay.p1Score.AddJudgeQueue(_player); //0
		}
	}

	player.recent_judge = judge;
	if (judge < 3) {
		if (g->gameplay.ghostBattle == 0 || _player == 0) {
			g->gameplay.lastMissTime = GetTimeWrap();
		}
		g->gameplay.misslayerTime[_player]= GetTimeWrap();
	}

	if (judge == 0) {
		player.judgecount[1]++;
		player.judgecount2[1]++;
	}
	else {
		player.judgecount[judge]++;
		player.judgecount2[judge]++;
	}

	int oldHp = ((int)player.HP[player.gaugeType] / 2) * 2;
	for (int gauge = 0; gauge < 6; gauge++) {
		int hp = ((int)player.HP[gauge] / 2) * 2;
		double damage;
		if (hp <= 30 && (!(gauge == 0 || gauge == 3) || g->gameplay.isCourse != 0) && judge <= 2) {
			damage = player.judge_damage[gauge][judge] * 0.6;
		}
		else {
			damage = player.judge_damage[gauge][judge];
		}
		player.HP[gauge] += damage;

		if (g->gameplay.isCourse == 0 && player.HP[gauge] <= 2.0 && (gauge == 0 || gauge == 3)) {
			player.HP[gauge] = 2.0;
		}

		if (player.HP[gauge] >= 100.0) player.HP[gauge] = 100.0;
		if (player.HP[gauge] < 0.0) player.HP[gauge] = 0.0;

		if (hp <= 0) player.HP[gauge] = 0; //prevents revive after death
	}
	if (g->config.play.m_gas)
		player.gaugeType = PerformGAS(g->gameplay, _player, g->config.play);

	int newHp = ((int)player.HP[player.gaugeType] / 2) * 2;
	if (oldHp <= 0) {
		newHp = 0;
		ResetTimeLapse(44 + _player, T);
	}
	else if (newHp != 100)
		ResetTimeLapse(44 + _player, T);

	if (oldHp < newHp) {
		if (newHp == 100) {
			ResetTimeLapse(42 + _player, T);
			SetTimeLapse(44 + _player, T);
		}
		else {
			SetTimeLapse(42 + _player, T);
		}
	}

	if (player.totalnotes > 0) {
		player.score = (player.judgecount[3] + (player.judgecount[4] + player.judgecount[5] * 2) * 2) * 50000ULL / player.totalnotes;
	}
	player.exscore = player.judgecount[4] + player.judgecount[5] * 2;

	if (player.note_current > 0) player.rate = player.exscore * 100 / (double)(player.note_current * 2);

	switch (judge) {
		case 1:
		case 2:
			player.now_combo = 0;
			player.now_combo_course = 0;
			break;
		case 3:
		case 4:
		case 5:
			player.now_combo++;
			if (player.now_combo > player.max_combo) player.max_combo = player.now_combo;
			player.now_combo_course++;
			if (player.now_combo_course > player.max_combo_course) player.max_combo_course = player.now_combo_course;
			break;
	}

	if (player.now_combo == player.totalnotes) SetTimeLapse(48 + _player, T); //fullcombo timer

	if (lane >= 10) {
		if (_player == 0) {
			g->gameplay.player[PLAYER_2].judge_draw = g->gameplay.player[PLAYER_1].recent_judge;
			g->gameplay.player[PLAYER_2].combo_song_draw = g->gameplay.player[PLAYER_1].now_combo;
			g->gameplay.player[PLAYER_2].combo_draw = g->gameplay.player[PLAYER_1].now_combo_course;
			SetTimeLapse(47, T);
			return 1;
		}
	}
	else if (_player == 0) {
		g->gameplay.player[PLAYER_1].judge_draw = g->gameplay.player[PLAYER_1].recent_judge;
		g->gameplay.player[PLAYER_1].combo_song_draw = g->gameplay.player[PLAYER_1].now_combo;
		g->gameplay.player[PLAYER_1].combo_draw = g->gameplay.player[PLAYER_1].now_combo_course;
		SetTimeLapse(46, T);
		return 1;
	}
	if (_player == 1 && lane >= 10) {
		g->gameplay.player[PLAYER_2].judge_draw = g->gameplay.player[PLAYER_2].recent_judge;
		g->gameplay.player[PLAYER_2].combo_song_draw = g->gameplay.player[PLAYER_2].now_combo;
		g->gameplay.player[PLAYER_2].combo_draw = g->gameplay.player[PLAYER_2].now_combo_course;
		SetTimeLapse(47, T);
	}
	return 1;
}

int ApplyJudgeMine(int judge, game *g, int _player, int lane, int damage) {

	if (g->gameplay.replay.status == 2) return 0; //playing replay
	if (g->gameplay.replay.status == 1) {
		AddReplayData(&g->gameplay.replay, GetTimeLapse(41, &g->timer1), _player*2 + (lane>=10) + 214, damage); //214 = 0xD6
	}

	auto& player = g->gameplay.player[_player];
	if (judge >= 0) {
		if (judge == 0) player.judgecount[1]++;
		else player.judgecount[judge]++;
	}
	player.judgecount[judge]++;

	for (int gauge = 0; gauge < 6; gauge++) {
		player.HP[gauge] -= damage;

		if (player.HP[gauge] <= 2.0 && (gauge == 0 || gauge == 3)) {
			player.HP[gauge] = 2.0;
		}
		if (player.HP[gauge] >= 100.0) {
			player.HP[gauge] = 100.0;
		}
		if (player.HP[gauge] < 0.0) {
			player.HP[gauge] = 0.0;
		}
	}
	if (g->config.play.m_gas)
		player.gaugeType = PerformGAS(g->gameplay, _player, g->config.play);

	if ((int)player.HP[player.gaugeType] / 2 != 50) ResetTimeLapse(44 + _player, &g->timer1);

	if (lane >= 10) {
		if (_player == 0) {
			g->gameplay.player[PLAYER_2].judge_draw = g->gameplay.player[PLAYER_1].recent_judge;
			g->gameplay.player[PLAYER_2].combo_song_draw = g->gameplay.player[PLAYER_1].now_combo;
			g->gameplay.player[PLAYER_2].combo_draw = g->gameplay.player[PLAYER_1].now_combo_course;
		}
		else if (_player == 1) {
			g->gameplay.player[PLAYER_2].judge_draw = g->gameplay.player[PLAYER_2].recent_judge;
			g->gameplay.player[PLAYER_2].combo_song_draw = g->gameplay.player[PLAYER_2].now_combo;
			g->gameplay.player[PLAYER_2].combo_draw = g->gameplay.player[PLAYER_2].now_combo_course;
		}

		SetTimeLapse(47, &g->timer1);
	}
	else if (_player == 0) {
		g->gameplay.player[PLAYER_1].judge_draw = g->gameplay.player[PLAYER_1].recent_judge;
		g->gameplay.player[PLAYER_1].combo_song_draw = g->gameplay.player[PLAYER_1].now_combo;
		g->gameplay.player[PLAYER_1].combo_draw = g->gameplay.player[PLAYER_1].now_combo_course;

		SetTimeLapse(46, &g->timer1);
	}

	return 1;
}


int DrawNotes(game *g, skstruct *sk, Timer *T, CONFIG_PLAY *cfg) {
	//TODO : refactor, test maniac mode
	DSTdraw tDdraw;

	SoundGetCurrentTime(&g->audio, &g->gameplay.muon);
	int drawStartHeight = 0;

	if (sk->dst_NOTE[1].dstCount > 0) {
		if (sk->horizontal == 0) {
			drawStartHeight = -( abs(g->skstruct.adjust.size_y) + (int)sk->dst_NOTE[1].draw->h );
		}
		else {
			drawStartHeight = -( abs(g->skstruct.adjust.size_x) + (int)sk->dst_NOTE[1].draw->w );
		}
	}

	int now = GetTimeWrap();

	for (int i = 0; i < 10; i++) {
		tDdraw = SetDSTdrawByTime(sk->dst_NOTE[i], GetTimeLapse(sk->dst_NOTE[i].timer, T)); //TODO : check this reeally memcpy

		sk->drBuf.isHidSud[i] = cfg->m_HIDSUD[PLAYER_1];
		if (cfg->m_HIDSUD[PLAYER_1] == 1) {
			sk->drBuf.top[i] = 0;
			sk->drBuf.bottom[i] = tDdraw.sortID * 0.6;
		}
		else if (cfg->m_HIDSUD[PLAYER_1] == 2) {
			sk->drBuf.top[i] = tDdraw.sortID * 0.6;
			sk->drBuf.bottom[i] = 480;
		}
		else if (cfg->m_HIDSUD[PLAYER_1] == 3) {
			sk->drBuf.top[i] = tDdraw.sortID * 0.55;
			sk->drBuf.bottom[i] = tDdraw.sortID * 0.65;
		}
		else {
			sk->drBuf.top[i] = 0;
			sk->drBuf.bottom[i] = 480;
		}
	}
	for (int i = 10; i < 20; i++) {
		tDdraw = SetDSTdrawByTime(sk->dst_NOTE[i], GetTimeLapse(sk->dst_NOTE[i].timer, T)); //TODO : check this reeally memcpy

		sk->drBuf.isHidSud[i] = cfg->m_HIDSUD[PLAYER_2];
		if (cfg->m_HIDSUD[PLAYER_2] == 1) {
			sk->drBuf.top[i] = 0;
			sk->drBuf.bottom[i] = (100 - cfg->lanecoverv[PLAYER_1]) * tDdraw.sortID / 200 + cfg->lanecoverv[PLAYER_1] * tDdraw.sortID / 100;
		}
		else if (cfg->m_HIDSUD[PLAYER_2] == 2) {
			sk->drBuf.top[i] = (100 - cfg->lanecoverv[PLAYER_1]) * tDdraw.sortID / 200 + cfg->lanecoverv[PLAYER_1] * tDdraw.sortID / 100;
			sk->drBuf.bottom[i] = 480;
		}
		else if (cfg->m_HIDSUD[PLAYER_2] == 3) {
			sk->drBuf.top[i] = (100 - cfg->lanecoverv[PLAYER_1]) * tDdraw.sortID / 100 * 4 / 10 + cfg->lanecoverv[PLAYER_1] * tDdraw.sortID / 100;
			sk->drBuf.bottom[i] = (100 - cfg->lanecoverv[PLAYER_1]) * tDdraw.sortID / 100 * 6 / 10 + cfg->lanecoverv[PLAYER_1] * tDdraw.sortID / 100;
		}
		else {
			sk->drBuf.top[i] = 0;
			sk->drBuf.bottom[i] = 480;
		}
	}
	g->gameplay.nabeatsu_x = 0.0;
	g->gameplay.nabeatsu_y = 0.0;
	if (cfg->m_nabeatsu > 0) {
		int sec = (int)(GetTimeLapse(41, T) / 1000.0) % 60;
		bool pass =	(sec == (sec / 3 * 3));
		if (cfg->m_nabeatsu >= 50) {
			pass = (30 <= sec && sec < 40) || pass;
			if (sec % 10 == 3) pass = true;
		}
		if ((int)(GetTimeLapse(41, T) / 1000.0) != 0 && pass) {

			int s = sin((int)GetTimeLapse(41, T) % 12345 / 12345.0 * pi2) * 200.0 + 1000.0; // 1000.0 +- 200.0
			g->gameplay.nabeatsu_x = sin((int)GetTimeLapse(41, T) % s / (double)s * pi2) * cfg->m_nabeatsu;

			s = sin((int)GetTimeLapse(41, T) % 10000 / 10000.0 * pi2) * 300.0 + 1234.0; // 1234.0 +- 300.0
			g->gameplay.nabeatsu_y = sin((int)GetTimeLapse(41, T) % s / (double)s * pi2) * cfg->m_nabeatsu * 0.75;
		}
	}
	if (cfg->m_earthquake > 0) {
		GetTimeLapse(41, T);
		g->gameplay.earthquake_x = sin((int)GetTimeLapse(41, T) % 1000 / 1000.0 * pi2) * cfg->m_earthquake;

		GetTimeLapse(41, T);
		g->gameplay.earthquake_y = sin((int)GetTimeLapse(41, T) % 1234 / 1234.0 * pi2) * cfg->m_earthquake * 0.75;
	}

	SoundGetCurrentTime(&g->audio, &g->gameplay.muon);
	double songtimer = RealTimeToBMSTime(&g->gameplay, GetTimeLapse(41, T) + cfg->judgetiming);
	double songtimer_render = RealTimeToRenderTime(&g->gameplay, GetTimeLapse(41, T) + cfg->judgetiming);
	if (g->gameplay.bpmChangedBmstime > 0) {
		songtimer = g->gameplay.bpmChangedBmstime * 2 - songtimer;
		songtimer_render = g->gameplay.bpmChangedBmstime * 2 - songtimer_render; 
	}

	int lineCount = 0;
	for (int i = g->gameplay.bmsobj_line.draw_count; i < g->gameplay.bmsobj_line.count; i++) {
		
		if (lineCount == 300) break; //max 300 measure_lines on screen
		lineCount++;

		int speed = cfg->hiSpeed[PLAYER_1];
		if (cfg->hiSpeed[PLAYER_2] < cfg->hiSpeed[PLAYER_1] && cfg->battle == 1) {
			speed = cfg->hiSpeed[PLAYER_2];
		}
		
		if (sk->dst_LINE[PLAYER_1].draw == nullptr) break; // Empty skin
		if ((sk->horizontal == 0 && sk->dst_LINE[PLAYER_1].draw->y + (songtimer_render - g->gameplay.bmsobj_line.notes[i].renderTiming)* speed * g->gameplay.speedmultiplier * (cfg->basespeed / 100.0) / 600.0 > drawStartHeight)
			|| (sk->horizontal == 1 && (g->gameplay.bmsobj_line.notes[i].renderTiming - songtimer_render)* speed * g->gameplay.speedmultiplier * (cfg->basespeed / 100.0) / 640.0 > drawStartHeight)) { 
						
			const float p1_lift = GetLiftOffsetY(*sk, *cfg, PLAYER_1);
			const float p2_lift = GetLiftOffsetY(*sk, *cfg, PLAYER_2);
			float p1_y = sk->adjust.note_y[PLAYER_1] + p1_lift + (songtimer_render - g->gameplay.bmsobj_line.notes[i].renderTiming)* cfg->hiSpeed[PLAYER_1] * g->gameplay.speedmultiplier * (cfg->basespeed / 100.0) / 600.0;
			float p2_y = sk->adjust.note_y[PLAYER_2] + p2_lift + (songtimer_render - g->gameplay.bmsobj_line.notes[i].renderTiming)* cfg->hiSpeed[PLAYER_1] * g->gameplay.speedmultiplier * (cfg->basespeed / 100.0) / 600.0;
			//NOTE: comment out these two lines cause measure_lines displayed under judge line. 
			// Left as a note since the solution may vary depending on the refactor goals.
			//if (p2_y > 0.0) p2_y = 0; //TOFIX : delete these for skinadjust
			//if (p1_y > 0.0) p1_y = 0.0;

			p2_y += g->gameplay.nabeatsu_y; //TOFIX : 1p 2p doesn't match (no nabeatsu_y on battle 2p measure_line). move it to below
			if (cfg->battle == OPTION_BATTLE_BATTLE) {
				p2_y = sk->adjust.note_y[PLAYER_2] + p2_lift + (songtimer_render - g->gameplay.bmsobj_line.notes[i].renderTiming)* cfg->hiSpeed[PLAYER_2] * g->gameplay.speedmultiplier * (cfg->basespeed / 100.0) / 600.0;
			}

			AddDrawingBuffer_PlayArea(&sk->drBuf, &sk->src_LINE[PLAYER_1], &sk->dst_LINE[PLAYER_1], T, g->gameplay.nabeatsu_x + sk->adjust.note_x[PLAYER_1], g->gameplay.nabeatsu_y + p1_y, 255, sk->adjust.size_x, 0.0, 1);
			AddDrawingBuffer_PlayArea(&sk->drBuf, &sk->src_LINE[PLAYER_2], &sk->dst_LINE[PLAYER_2], T, g->gameplay.nabeatsu_x + sk->adjust.note_x[PLAYER_2], p2_y, 255, sk->adjust.size_x, 0.0, 1);

			if (g->gameplay.bmsobj_line.notes[i].bmsTiming < songtimer) {
				g->gameplay.bmsobj_line.draw_count++;
			}
		}
	}

	for (int key = 0; key < 20; key++) {
		int speed;
		if (key < 10 || cfg->battle != OPTION_BATTLE_BATTLE) speed = cfg->hiSpeed[PLAYER_1];
		else speed = cfg->hiSpeed[PLAYER_2];

		bool isDpGbattle = (key > 9 && g->gameplay.ghostBattle);

		for (int i = g->gameplay.bmsobj_note[key].draw_count; i < g->gameplay.bmsobj_note[key].count; i++) {
			if (sk->dst_NOTE[key].dstCount > 0) {
				if (sk->horizontal != 0 || sk->dst_NOTE[key].draw->y + cfg->basespeed / 100.0 * g->gameplay.speedmultiplier * speed * (songtimer_render - g->gameplay.bmsobj_note[key].notes[i].renderTiming) / 600.0 <= drawStartHeight) {
					if (sk->horizontal != 1 || (g->gameplay.bmsobj_note[key].notes[i].renderTiming - songtimer_render) * g->gameplay.speedmultiplier * speed * (cfg->basespeed / 100.0) / 600.0 >= 640.0) {
						if (g->gameplay.bmsobj_note[key].notes[i].bmsTiming > songtimer) {
							break;
						}
						// continue;
					}
				}

				int note_x, note_y, notesize_x, notesize_y, noteL_y;
				LaneStruct &thisLane = g->gameplay.bmsobj_note[key];

				note_y = (songtimer_render - thisLane.notes[i].renderTiming) * (cfg->basespeed / 100.0) * g->gameplay.speedmultiplier * speed / 600.0;
				noteL_y = (songtimer_render - thisLane.notes[i].renderTiming_ln) * (cfg->basespeed / 100.0) * g->gameplay.speedmultiplier * speed / 600.0;

				float pos_y = 0.0;
				if (sk->dst_NOTE[key].draw->y != 0.0) {
					pos_y = -note_y / sk->dst_NOTE[key].draw->y;
				}
				float pos_yl = 0.0;
				if (sk->dst_NOTE[key].draw->y != 0.0) {
					pos_yl = -noteL_y / sk->dst_NOTE[key].draw->y;
				}

				if (cfg->m_accel == 1) {
					note_y = sin(pos_y * pi_half) * (-sk->dst_NOTE[key].draw->y);
					noteL_y = sin(pos_yl * pi_half) * (-sk->dst_NOTE[key].draw->y);
				}
				else if (cfg->m_accel == 2) {
					note_y = (1-cos(pos_y * pi_half)) * (-sk->dst_NOTE[key].draw->y);
					noteL_y = (1-cos(pos_yl * pi_half)) * (-sk->dst_NOTE[key].draw->y);
				}
				else if (cfg->m_accel == 3) {
					if ((i + key) % 2 == 0) {
						note_y = sin(pos_y * pi_half) * (-sk->dst_NOTE[key].draw->y);
						noteL_y = sin(pos_yl * pi_half) * (-sk->dst_NOTE[key].draw->y);
					}
					else {
						note_y = (1 - cos(pos_y * pi_half)) * (-sk->dst_NOTE[key].draw->y);
						noteL_y = (1 - cos(pos_yl * pi_half)) * (-sk->dst_NOTE[key].draw->y);
					}
				}

				if (note_y > 0.0) note_y = 0.0;
				if (noteL_y > 0.0) noteL_y = 0.0;
				
				if (key < 10) {
					note_x = sk->adjust.note_x[PLAYER_1] + g->gameplay.nabeatsu_x + 0.0;
					note_y = sk->adjust.note_y[PLAYER_1] + GetLiftOffsetY(*sk, *cfg, PLAYER_1) + g->gameplay.nabeatsu_y + note_y;
					noteL_y = sk->adjust.note_y[PLAYER_1] + GetLiftOffsetY(*sk, *cfg, PLAYER_1) + g->gameplay.nabeatsu_y + noteL_y;
				}
				else {
					note_x = sk->adjust.note_x[PLAYER_2] + g->gameplay.nabeatsu_x + 0.0;
					note_y = sk->adjust.note_y[PLAYER_2] + GetLiftOffsetY(*sk, *cfg, PLAYER_2) + g->gameplay.nabeatsu_y + note_y;
					noteL_y = sk->adjust.note_y[PLAYER_2] + GetLiftOffsetY(*sk, *cfg, PLAYER_2) + g->gameplay.nabeatsu_y + noteL_y;
				}
				notesize_x = sk->adjust.size_x + 0.0;
				notesize_y = sk->adjust.size_y + 0.0;

				if (cfg->m_heartbeat > 0) {
					notesize_x += sin((((i + key * 2) * 50 + now) % 500 / 500.0) * 2 * pi) * cfg->m_heartbeat * 2;
					notesize_y += sin((((i + key * 2) * 50 + now) % 500 / 500.0) * 2 * pi) * cfg->m_heartbeat;
				}
				if (cfg->m_tornado > 0) {
					note_x = (float)cfg->m_tornado * note_y * -0.5 * sin(((double)key / 10.0 + (double)(now % 1000) / 1000.0) * pi2) / 100.0;
				}
				if (cfg->m_superloop > 0) {
					VECTOR v;
					v.x = note_x;
					v.y = note_y;
					int d = (120 - cfg->m_superloop) * 50;
					
					VectorRotationZ(&v, &v, (now % d) / (double)d * pi2);
					noteL_y = v.y + noteL_y - note_y;
					note_y = v.y;
					note_x = v.x;
				}
				if (cfg->m_sincurve > 0) {
					note_x += sin((double)(cfg->m_sincurve / 10) * pi * pos_y) * cfg->m_sincurve;
				}
				if (cfg->m_spiral > 0) {
					float f = (i % 2 == 0) ? 1.0 : -1.0;
					f *= pos_y * cfg->m_spiral;
					note_x += sin((double)((now + (i * 7 + key) * 30) % 300 / 300.0 * pi2)) * f;
					note_y += cos((double)((now + (i * 7 + key) * 30) % 300 / 300.0 * pi2)) * f;
					noteL_y += cos((double)((now + (i * 7 + key) * 30) % 300 / 300.0 * pi2)) * f;
				}
				if (cfg->m_sidejump > 0) {
					float f = (i % 2 == 0) ? 1.0 : -1.0;
					f *= pos_y * cfg->m_sidejump;
					note_x += sin((double)((key * 50 + i * 77 + now) % 500 / 500.0 * pi2)) * f;
					note_y -= fabs(cos((double)((key * 50 + i * 77 + now) % 500 / 500.0 * pi2)) * f);
					noteL_y -= fabs(cos((double)((key * 50 + i * 77 + now) % 500 / 500.0 * pi2)) * f);
				}
				if (cfg->m_wave > 0) {
					note_y += (float)cfg->m_wave * pos_y * pos_y * sin((double) ((key * 100 + now) % 1000 / 1000.0 * pi2));
					noteL_y += (float)cfg->m_wave * pos_yl * pos_yl * sin((double)((key * 100 + now) % 1000 / 1000.0 * pi2));
				}
				if (cfg->m_char > 0 && ((key + i) % ((100 - cfg->m_char) * 2 / 10 + 2)) == 0) {
					note_y *= 3.0;
					noteL_y *= 3.0;
				}
				if (g->skstruct.horizontal == 1) {
					int tmp = note_y;
					note_y = note_x;
					note_x = tmp * -1.0;
				}

				if (g->gameplay.isAutoplay == 0 && g->gameplay.bmsobj_note[key].autoplay == 0 && isDpGbattle == 0) {
					if (g->gameplay.bmsobj_note[key].notes[i].mine > 0) {
						AddDrawingBuffer_PlayArea(&sk->drBuf, &sk->src_MINE[key], &sk->dst_NOTE[key], T, note_x, note_y, 255, notesize_x, notesize_y, 1);
					}
					else if (g->gameplay.bmsobj_note[key].notes[i].realTiming_ln <= g->gameplay.bmsobj_note[key].notes[i].realTiming || g->gameplay.bmsobj_note[key].notes[i].realTiming_ln < 0.0) {
						AddDrawingBuffer_PlayArea(&sk->drBuf, &sk->src_NOTE[key], &sk->dst_NOTE[key], T, note_x, note_y, 255, notesize_x, notesize_y, 1);
					}
					else {
						AddDrawingBuffer_LN(&sk->drBuf, &sk->src_LN_START[key], &sk->src_LN_END[key], &sk->src_LN_BODY[key], &sk->dst_NOTE[key], T, note_x, note_y, noteL_y, notesize_x, notesize_y, g->gameplay.bmsobj_note[key].notes[i].active);
					}

					if ((g->gameplay.bmsobj_note[key].notes[i].active == -1 || (g->gameplay.player[PLAYER_1].totalnotes <= g->gameplay.player[PLAYER_1].note_current && g->gameplay.replay.status == 2)) && g->gameplay.bmsobj_note[key].notes[i].bmsTiming <= songtimer && g->gameplay.bmsobj_note[key].notes[i].bmsTiming_ln <= songtimer) {
						g->gameplay.bmsobj_note[key].draw_count++;
					}
				}
				else {
					bool isAuto = g->gameplay.bmsobj_note[key].autoplay;
					bool isLnActive = g->gameplay.bmsobj_note[key].notes[i].bmsTiming <= songtimer && g->gameplay.bmsobj_note[key].notes[i].bmsTiming_ln > songtimer;

					if (isAuto && !isDpGbattle) {
						if (g->gameplay.bmsobj_note[key].notes[i].mine > 0) {
							AddDrawingBuffer_PlayArea(&sk->drBuf, &sk->src_AUTO_MINE[key], &sk->dst_NOTE[key], T, note_x, note_y, 255, notesize_x, notesize_y, 1);
						}
						else if ((g->gameplay.bmsobj_note[key].notes[i].realTiming_ln <= g->gameplay.bmsobj_note[key].notes[i].realTiming || g->gameplay.bmsobj_note[key].notes[i].bmsTiming_ln <= g->gameplay.bmsobj_note[key].notes[i].bmsTiming || g->gameplay.bmsobj_note[key].notes[i].realTiming_ln < 0.0)) {
							AddDrawingBuffer_PlayArea(&sk->drBuf, &sk->src_AUTO_NOTE[key], &sk->dst_NOTE[key], T, note_x, note_y, 255, notesize_x, notesize_y, 1);
						}
						else {
							AddDrawingBuffer_LN(&sk->drBuf, &sk->src_AUTO_LN_START[key], &sk->src_AUTO_LN_END[key], &sk->src_AUTO_LN_BODY[key], &sk->dst_NOTE[key], T, note_x, note_y, noteL_y, notesize_x, notesize_y, isLnActive ? 5 : 0);
						}

						if (g->gameplay.bmsobj_note[key].notes[i].bmsTiming <= songtimer && g->gameplay.bmsobj_note[key].notes[i].bmsTiming_ln <= songtimer) {
							if (g->gameplay.bmsobj_note[key].notes[i].mine <= 0) {
								int p = PLAYER_1;
								if (cfg->battle == OPTION_BATTLE_BATTLE) p = key / 10; //key>=10 p=1 (dp)

								g->gameplay.player[p].note_current++;
								g->gameplay.player[p].note_current2++;
							}
							g->gameplay.bmsobj_note[key].draw_count++;
						}
					}
					else {
						if (g->gameplay.bmsobj_note[key].notes[i].mine > 0){
							if (isAuto) {
								AddDrawingBuffer_PlayArea(&sk->drBuf, &sk->src_AUTO_MINE[key], &sk->dst_NOTE[key], T, note_x, note_y, 255, notesize_x, notesize_y, 1);
							}
							else {
								AddDrawingBuffer_PlayArea(&sk->drBuf, &sk->src_MINE[key], &sk->dst_NOTE[key], T, note_x, note_y, 255, notesize_x, notesize_y, 1);
							}
						}
						else if ((g->gameplay.bmsobj_note[key].notes[i].realTiming_ln <= g->gameplay.bmsobj_note[key].notes[i].realTiming || g->gameplay.bmsobj_note[key].notes[i].bmsTiming_ln <= g->gameplay.bmsobj_note[key].notes[i].bmsTiming || g->gameplay.bmsobj_note[key].notes[i].realTiming_ln < 0.0)) {
							if (isAuto) {
								AddDrawingBuffer_PlayArea(&sk->drBuf, &sk->src_AUTO_NOTE[key], &sk->dst_NOTE[key], T, note_x, note_y, 255, notesize_x, notesize_y, 1);
							}
							else {
								AddDrawingBuffer_PlayArea(&sk->drBuf, &sk->src_NOTE[key], &sk->dst_NOTE[key], T, note_x, note_y, 255, notesize_x, notesize_y, 1);
							}
						}
						else {
							if (isAuto) {
								AddDrawingBuffer_LN(&sk->drBuf, &sk->src_AUTO_LN_START[key], &sk->src_AUTO_LN_END[key], &sk->src_AUTO_LN_BODY[key], &sk->dst_NOTE[key], T, note_x, note_y, noteL_y, notesize_x, notesize_y, isLnActive ? 5 : 0);
							}
							else {
								AddDrawingBuffer_LN(&sk->drBuf, &sk->src_LN_START[key], &sk->src_LN_END[key], &sk->src_LN_BODY[key], &sk->dst_NOTE[key], T, note_x, note_y, noteL_y, notesize_x, notesize_y, isLnActive ? 5 : 0);
							}

							if (g->gameplay.bmsobj_note[key].notes[i].bmsTiming <= songtimer && g->gameplay.bmsobj_note[key].notes[i].bmsTiming_ln >= songtimer && GetTimeLapse(70 + key, T) == -1.0) {
								ResetTimeLapse(50 + key, T);
								SetTimeLapse(70 + key, T);
								SetTimeLapse(100 + key, T);
								ResetTimeLapse(120 + key, T);
							}
						}
						

						if (g->gameplay.bmsobj_note[key].notes[i].bmsTiming <= songtimer && g->gameplay.bmsobj_note[key].notes[i].bmsTiming_ln <= songtimer) {
							if (g->gameplay.bmsobj_note[key].notes[i].mine <= 0) {
								SetTimeLapse(50 + key, T);
								ResetTimeLapse(70 + key, T);

								if (GetTimeLapse(100 + key, T) == -1.0) {
									SetTimeLapse(100 + key, T);
									ResetTimeLapse(120 + key, T);
								}

								if (isDpGbattle) {
									do {
										ApplyJudgeNote(g->gameplay.targetScore.GetJudgeFromQueue(), g, 1, key, T, 0);
									} while (g->gameplay.targetScore.DealJudgeFromQueue() == 0);
									g->gameplay.bmsobj_note[key].draw_count++;
								}
								else if (cfg->battle == OPTION_BATTLE_BATTLE || (g->skinData.select > 11 && g->procSelecter == SCENE_SKINSELECT)) {
									if (g->net.rankingData.target_ID <= 0 || g->gameplay.targetScore.ghostReadCount <= 0) {
										ApplyJudgeNote(5, g, key / 10, key, T, 0);
										g->gameplay.bmsobj_note[key].draw_count++;
									}
									else {
										do {
											ApplyJudgeNote(g->gameplay.targetScore.GetJudgeFromQueue(), g, key/10, key, T, 0);
										} while (g->gameplay.targetScore.DealJudgeFromQueue() == 0);
										g->gameplay.bmsobj_note[key].draw_count++;
									}
								}
								else {
									if (g->net.rankingData.target_ID <= 0 || g->gameplay.targetScore.ghostReadCount <= 0) {
										ApplyJudgeNote(5, g, 0, key, T, 0);
										g->gameplay.bmsobj_note[key].draw_count++;
									}
									else {
										do {
											ApplyJudgeNote(g->gameplay.targetScore.GetJudgeFromQueue(), g, 0, key, T, 0);
										} while (g->gameplay.targetScore.DealJudgeFromQueue() == 0);
										g->gameplay.bmsobj_note[key].draw_count++;
									}
								}
							}
							else {
								g->gameplay.bmsobj_note[key].draw_count++;
							}
						}
					}
				}
			}
		}
		
		if ((g->gameplay.isAutoplay || isDpGbattle) && GetTimeLapse(50 + key, T) >= 80.0 && GetTimeLapse(100 + key, T) > 0.0) {
			ResetTimeLapse(100 + key, T);
			SetTimeLapse(120 + key, T);
		}
	}

	return 1;
}





int DrawJudgeCombo(game *g, skstruct *sk, Timer *T, CONFIG_PLAY *cfg){
	int judge, combo;

	/* not silent */
	if (cfg->autojudge != 2) {
		for (int p : { PLAYER_1, PLAYER_2 }) {
			judge = g->gameplay.player[p].judge_draw;
			combo = g->gameplay.player[p].combo_draw;
			if (judge < 3) {
				combo = 0;
			}
			AddDrawingBuffer_JudgeCombo(&sk->drBuf, &sk->src_NOWJUDGE[p][judge], &sk->dst_NOWJUDGE[p][judge], &sk->src_NOWCOMBO[p][judge], &sk->dst_NOWCOMBO[p][judge], T, combo, sk->adjust.judge_x, sk->adjust.judge_y + (int)GetLiftOffsetY(*sk, *cfg, p));
		}
	}
	return 1;
}

int DrawHPgauge(game *g){
	char survival;

	for (int i = 0; i < 2; i++) {
		if (g->gameplay.isCourse == 0 && (g->gameplay.player[i].gaugeType == OPTION_GAUGE_GROOVE || g->gameplay.player[i].gaugeType == OPTION_GAUGE_EASY)) {
			survival = 0;
		}
		else {
			survival = 1;
		}
		AddDrawingBuffer_Gauge(&g->skstruct.drBuf, &g->skstruct.src_GROOVEGAUGE[i], &g->skstruct.dst_GROOVEGAUGE[i], &g->timer1, g->gameplay.player[i].HP_print / 2, survival);
	}
	return 1;
}





int JudgeToScore(int judge, game *g, int player, int lane, char isReplay) {
	return ApplyJudgeNote(judge, g, player, lane, &g->timer1, isReplay);
}

static void UpdateFastSlowDisplay(gameplay& gp, int player, int lane) {
	// In DP, both sides belong to PLAYER_1, so use the lane to determine the display side.
	const int side = (lane >= 10) ? PLAYER_2 : PLAYER_1;
	gp.lastFastSlowBySide[side] = gp.player[player].extendedColumnStats[lane].lastFastSlow;
	gp.lastHitOffsetBySide[side] = gp.player[player].extendedColumnStats[lane].lastHitOffset;
}

int ProcSinglenote(game *g, int lane, int keypress, int timing, int player) {
	NoteStruct &note = g->gameplay.bmsobj_note[lane].notes[g->gameplay.bmsobj_note[lane].note_count];
	EXTENDEDPLAYERSTATS& extendedStats = g->gameplay.player[player].extendedStats;
	EXTENDEDPLAYERSTATS& extendedColumnStats = g->gameplay.player[player].extendedColumnStats[lane];
	EXTENDEDPLAYERSTATS& extendedStatsCourse = g->gameplay.player[player].extendedStatsCourse;
	EXTENDEDPLAYERSTATS& extendedColumnStatsCourse = g->gameplay.player[player].extendedColumnStatsCourse[lane];
	int& lastOffsetColumnIdx = g->gameplay.player[player].lastJudgedColumnIdx;
	if (note.mine > 0) {
		if (keypress == 1 && note.realTiming - (double)timing < (double)g->gameplay.player[player].judgetime[4]) {
			ApplyJudgeMine(0, g, player, lane, note.mine);

			if (g->gameplay.keysound[0].load)
				PlaySound(&g->audio, &g->gameplay.keysound[0], g->audio.chnKey, -1);
			else
				PlaySound(&g->audio, &g->audio.sysSound.mine, g->audio.chnKey, -1);
		}
		else if ((double)timing <= note.realTiming)
			return 0;
		else if (keypress == 1 || keypress == 2) {
			ApplyJudgeMine(0, g, player, lane, note.mine);

			if (g->gameplay.keysound[0].load)
				PlaySound(&g->audio, &g->gameplay.keysound[0], g->audio.chnKey, -1);
			else
				PlaySound(&g->audio, &g->audio.sysSound.mine, g->audio.chnKey, -1);
		}

		note.active = -1;
		g->gameplay.bmsobj_note[lane].note_count++;
		return 0;
	}
	else {
		//passed note
		if ((double)timing - note.realTiming > (double)g->gameplay.player[player].judgetime[2] && g->gameplay.player[player].note_current < g->gameplay.player[player].totalnotes) {
			ApplyJudgeNote(1, g, player, lane, &g->timer1, 0);
			g->gameplay.bmsobj_note[lane].noteVal = note.val;
			note.active = -1;
			g->gameplay.bmsobj_note[lane].note_count++;
			auto increment_extended = [](EXTENDEDPLAYERSTATS& stats) {
				stats.lpr++;
				stats.cb++;
				stats.noteCount++;
				stats.lastFastSlow = 2;
			};
			increment_extended(extendedStats);
			increment_extended(extendedColumnStats);
			increment_extended(extendedStatsCourse);
			increment_extended(extendedColumnStatsCourse);
			UpdateFastSlowDisplay(g->gameplay, player, lane);
			return 0;
		}
		if (keypress != 1) return 0;

		int offset = timing - (int)note.realTiming;
		int gap = std::abs(offset);
		bool isFast = offset < 0;

		if (gap <= g->gameplay.player[player].judgetime[5] && g->gameplay.player[player].note_current < g->gameplay.player[player].totalnotes) {
			g->gameplay.autojudge_midcount++;
			g->gameplay.autojudge_midsum += timing - (int)note.realTiming;
			JudgeToScore(5, g, player, lane, 0);
			g->gameplay.bmsobj_note[lane].noteVal = note.val;
			PlaySound(&g->audio, &g->gameplay.keysound[g->gameplay.bmsobj_note[lane].noteVal], g->audio.chnStageKey[note.stage], note.stage);
			note.active = -1;
			g->gameplay.bmsobj_note[lane].note_count++;
			SetTimeLapse(50 + lane, &g->timer1);
			auto increment_extended = [](EXTENDEDPLAYERSTATS& stats, bool isFast, int offset) {
				isFast ? stats.epg++ : stats.lpg++;
				stats.lastFastSlow = 0;
				stats.noteCount++;
				stats.lastHitOffset = offset;
			};
			increment_extended(extendedStats, isFast, offset);
			increment_extended(extendedColumnStats, isFast, offset);
			increment_extended(extendedStatsCourse, isFast, offset);
			increment_extended(extendedColumnStatsCourse, isFast, offset);
			UpdateFastSlowDisplay(g->gameplay, player, lane);
			lastOffsetColumnIdx = lane;
			g->gameplay.player[player].hiterror.notes.push({ offset, timing, Judgement::PGREAT });
			g->gameplay.player[player].hiterror.ema.add(static_cast<double>(offset));
			if (player == 0) {
				if (lane < 10) {
					g->gameplay.player[player].hiterror.notes_dp_p1.push({ offset, timing, Judgement::PGREAT });
					g->gameplay.player[player].hiterror.ema_dp_p1.add(static_cast<double>(offset));
				}
				else {
					g->gameplay.player[player].hiterror.notes_dp_p2.push({ offset, timing, Judgement::PGREAT });
					g->gameplay.player[player].hiterror.ema_dp_p2.add(static_cast<double>(offset));
				}
			}
			return 1;
		}
		if (gap <= g->gameplay.player[player].judgetime[4] && g->gameplay.player[player].note_current < g->gameplay.player[player].totalnotes) {
			g->gameplay.autojudge_midcount++;
			g->gameplay.autojudge_midsum += timing - (int)note.realTiming;
			JudgeToScore(4, g, player, lane, 0);
			g->gameplay.bmsobj_note[lane].noteVal = note.val;
			PlaySound(&g->audio, &g->gameplay.keysound[g->gameplay.bmsobj_note[lane].noteVal], g->audio.chnStageKey[note.stage], note.stage);
			note.active = -1;
			g->gameplay.bmsobj_note[lane].note_count++;
			SetTimeLapse(50 + lane, &g->timer1);
			auto increment_extended = [](EXTENDEDPLAYERSTATS& stats, bool isFast, int offset) {
				isFast ? stats.egr++ : stats.lgr++;
				isFast ? stats.fast++ : stats.slow++;
				stats.lastFastSlow = isFast ? 1 : 2;
				stats.noteCount++;
				stats.lastHitOffset = offset;
			};
			increment_extended(extendedStats, isFast, offset);
			increment_extended(extendedColumnStats, isFast, offset);
			increment_extended(extendedStatsCourse, isFast, offset);
			increment_extended(extendedColumnStatsCourse, isFast, offset);
			UpdateFastSlowDisplay(g->gameplay, player, lane);
			lastOffsetColumnIdx = lane;
			g->gameplay.player[player].hiterror.notes.push({ offset, timing, Judgement::GREAT });
			g->gameplay.player[player].hiterror.ema.add(static_cast<double>(offset));
			if (player == 0) {
				if (lane < 10) {
					g->gameplay.player[player].hiterror.notes_dp_p1.push({ offset, timing, Judgement::GREAT });
					g->gameplay.player[player].hiterror.ema_dp_p1.add(static_cast<double>(offset));
				}
				else {
					g->gameplay.player[player].hiterror.notes_dp_p2.push({ offset, timing, Judgement::GREAT });
					g->gameplay.player[player].hiterror.ema_dp_p2.add(static_cast<double>(offset));
				}
			}
			return 1;
		}
		if (gap <= g->gameplay.player[player].judgetime[3] && g->gameplay.player[player].note_current < g->gameplay.player[player].totalnotes) {
			g->gameplay.autojudge_midcount++;
			g->gameplay.autojudge_midsum += timing - (int)note.realTiming;
			JudgeToScore(3, g, player, lane, 0);
			g->gameplay.bmsobj_note[lane].noteVal = note.val;
			PlaySound(&g->audio, &g->gameplay.keysound[g->gameplay.bmsobj_note[lane].noteVal], g->audio.chnStageKey[note.stage], note.stage);
			note.active = -1;
			g->gameplay.bmsobj_note[lane].note_count++;
			auto increment_extended = [](EXTENDEDPLAYERSTATS& stats, bool isFast, int offset) {
				isFast ? stats.egd++ : stats.lgd++;
				isFast ? stats.fast++ : stats.slow++;
				stats.lastFastSlow = isFast ? 1 : 2;
				stats.noteCount++;
				stats.lastHitOffset = offset;
			};
			increment_extended(extendedStats, isFast, offset);
			increment_extended(extendedColumnStats, isFast, offset);
			increment_extended(extendedStatsCourse, isFast, offset);
			increment_extended(extendedColumnStatsCourse, isFast, offset);
			UpdateFastSlowDisplay(g->gameplay, player, lane);
			lastOffsetColumnIdx = lane;
			g->gameplay.player[player].hiterror.notes.push({ offset, timing, Judgement::GOOD });
			g->gameplay.player[player].hiterror.ema.add(static_cast<double>(offset));
			if (player == 0) {
				if (lane < 10) {
					g->gameplay.player[player].hiterror.notes_dp_p1.push({ offset, timing, Judgement::GOOD });
					g->gameplay.player[player].hiterror.ema_dp_p1.add(static_cast<double>(offset));
				}
				else {
					g->gameplay.player[player].hiterror.notes_dp_p2.push({ offset, timing, Judgement::GOOD });
					g->gameplay.player[player].hiterror.ema_dp_p2.add(static_cast<double>(offset));
				}
			}
			return 1;
		}


		if (gap <= g->gameplay.player[player].judgetime[2] && g->gameplay.player[player].note_current < g->gameplay.player[player].totalnotes) {
			g->gameplay.autojudge_midcount++;
			g->gameplay.autojudge_midsum += timing - (int)note.realTiming;
			JudgeToScore(2, g, player, lane, 0);
			g->gameplay.bmsobj_note[lane].noteVal = note.val;
			PlaySound(&g->audio, &g->gameplay.keysound[g->gameplay.bmsobj_note[lane].noteVal], g->audio.chnStageKey[note.stage], note.stage);
			note.active = -1;
			g->gameplay.bmsobj_note[lane].note_count++;
			auto increment_extended = [](EXTENDEDPLAYERSTATS& stats, bool isFast, int offset) {
				isFast ? stats.ebd++ : stats.lbd++;
				isFast ? stats.fast++ : stats.slow++;
				stats.cb++;
				stats.lastFastSlow = isFast ? 1 : 2;
				stats.noteCount++;
				stats.lastHitOffset = offset;
			};
			increment_extended(extendedStats, isFast, offset);
			increment_extended(extendedColumnStats, isFast, offset);
			increment_extended(extendedStatsCourse, isFast, offset);
			increment_extended(extendedColumnStatsCourse, isFast, offset);
			UpdateFastSlowDisplay(g->gameplay, player, lane);
			lastOffsetColumnIdx = lane;
			g->gameplay.player[player].hiterror.notes.push({ offset, timing, Judgement::BAD });
			g->gameplay.player[player].hiterror.ema.add(static_cast<double>(offset));
			if (player == 0) {
				if (lane < 10) {
					g->gameplay.player[player].hiterror.notes_dp_p1.push({ offset, timing, Judgement::BAD });
					g->gameplay.player[player].hiterror.ema_dp_p1.add(static_cast<double>(offset));
				}
				else {
					g->gameplay.player[player].hiterror.notes_dp_p2.push({ offset, timing, Judgement::BAD });
					g->gameplay.player[player].hiterror.ema_dp_p2.add(static_cast<double>(offset));
				}
			}

			if (g->gameplay.bmsobj_note[lane].note_count < g->gameplay.bmsobj_note[lane].size && abs(timing - (int)g->gameplay.bmsobj_note[lane].notes[g->gameplay.bmsobj_note[lane].note_count].realTiming) <= g->gameplay.player[player].judgetime[2]) {
				ProcSinglenote(g, lane, 1, timing, player);
				return 1;
			}
			return 1;
		}
		if ((int)note.realTiming - timing < g->gameplay.player[player].judgetime[1] && g->gameplay.player[player].note_current < g->gameplay.player[player].totalnotes) {
			JudgeToScore(0, g, player, lane, 0);
			g->gameplay.bmsobj_note[lane].noteVal = note.val;
			PlaySound(&g->audio, &g->gameplay.keysound[g->gameplay.bmsobj_note[lane].noteVal], g->audio.chnStageKey[note.stage], note.stage);
			auto increment_extended = [](EXTENDEDPLAYERSTATS& stats) {
				stats.epr++;
				stats.lastFastSlow = 1;
			};
			increment_extended(extendedStats);
			increment_extended(extendedColumnStats);
			increment_extended(extendedStatsCourse);
			increment_extended(extendedColumnStatsCourse);
			UpdateFastSlowDisplay(g->gameplay, player, lane);
			return 1;
		}

		if(0 < g->gameplay.bmsobj_note[lane].noteVal && g->gameplay.bmsobj_note[lane].noteVal < SLOTS)
			PlaySound(&g->audio, &g->gameplay.keysound[g->gameplay.bmsobj_note[lane].noteVal], g->audio.chnStageKey[note.stage], note.stage);
		return 1;
	}
}

int ProcLongnote(game *g, int lane, int keypress, int timing, int player) {
	
	NoteStruct &note = g->gameplay.bmsobj_note[lane].notes[g->gameplay.bmsobj_note[lane].note_count];
	EXTENDEDPLAYERSTATS& extendedStats = g->gameplay.player[player].extendedStats;
	EXTENDEDPLAYERSTATS& extendedColumnStats = g->gameplay.player[player].extendedColumnStats[lane];
	EXTENDEDPLAYERSTATS& extendedStatsCourse = g->gameplay.player[player].extendedStatsCourse;
	EXTENDEDPLAYERSTATS& extendedColumnStatsCourse = g->gameplay.player[player].extendedColumnStatsCourse[lane];
	int& lastOffsetColumnIdx = g->gameplay.player[player].lastJudgedColumnIdx;

	if ((double)timing - note.realTiming > (double)g->gameplay.player[player].judgetime[3] && note.active <= 0) {
		ApplyJudgeNote(1, g, player, lane, &g->timer1, 0);
		g->gameplay.bmsobj_note[lane].noteVal = note.val;
		note.active = -1;
		g->gameplay.bmsobj_note[lane].note_count++;
		ResetTimeLapse(70 + lane, &g->timer1);
		auto increment_extended = [](EXTENDEDPLAYERSTATS& stats) {
			stats.lpr++;
			stats.cb++;
			stats.noteCount++;
			stats.lastFastSlow = 2;
		};
		increment_extended(extendedStats);
		increment_extended(extendedColumnStats);
		increment_extended(extendedStatsCourse);
		increment_extended(extendedColumnStatsCourse);
		UpdateFastSlowDisplay(g->gameplay, player, lane);
		return 0;
	}

	if (keypress == 1) {
		int offset = timing - (int)note.realTiming;
		int gap = std::abs(offset);
		bool isFast = offset < 0;

		if (gap <= g->gameplay.player[player].judgetime[5]) {
			g->gameplay.bmsobj_note[lane].noteVal = note.val;
			PlaySound(&g->audio, &g->gameplay.keysound[g->gameplay.bmsobj_note[lane].noteVal], g->audio.chnStageKey[note.stage], note.stage);
			note.active = 5;
			note.lnHeadFast = isFast;
			auto increment_extended = [](EXTENDEDPLAYERSTATS& stats, int offset) {
				stats.lastFastSlow = 0;
				stats.lastHitOffset = offset;
			};
			increment_extended(extendedStats, offset);
			increment_extended(extendedColumnStats, offset);
			increment_extended(extendedStatsCourse, offset);
			increment_extended(extendedColumnStatsCourse, offset);
			UpdateFastSlowDisplay(g->gameplay, player, lane);
			lastOffsetColumnIdx = lane;

			SetTimeLapse(70 + lane, &g->timer1);
			return 1;
		}
		else if (gap <= g->gameplay.player[player].judgetime[4]) {
			g->gameplay.bmsobj_note[lane].noteVal = note.val;
			PlaySound(&g->audio, &g->gameplay.keysound[g->gameplay.bmsobj_note[lane].noteVal], g->audio.chnStageKey[note.stage], note.stage);
			note.active = 4;
			note.lnHeadFast = isFast;
			auto increment_extended = [](EXTENDEDPLAYERSTATS& stats, int offset, bool isFast) {
				isFast ? stats.fast++ : stats.slow++;
				stats.lastFastSlow = isFast ? 1 : 2;
				stats.lastHitOffset = offset;
			};
			increment_extended(extendedStats, offset, isFast);
			increment_extended(extendedColumnStats, offset, isFast);
			increment_extended(extendedStatsCourse, offset, isFast);
			increment_extended(extendedColumnStatsCourse, offset, isFast);
			UpdateFastSlowDisplay(g->gameplay, player, lane);
			lastOffsetColumnIdx = lane;

			SetTimeLapse(70 + lane, &g->timer1);
			return 1;
		}
		else if (gap <= g->gameplay.player[player].judgetime[3]) {
			g->gameplay.bmsobj_note[lane].noteVal = note.val;
			PlaySound(&g->audio, &g->gameplay.keysound[g->gameplay.bmsobj_note[lane].noteVal], g->audio.chnStageKey[note.stage], note.stage);
			note.active = 3;
			note.lnHeadFast = isFast;
			auto increment_extended = [](EXTENDEDPLAYERSTATS& stats, int offset, bool isFast) {
				isFast ? stats.fast++ : stats.slow++;
				stats.lastFastSlow = isFast ? 1 : 2;
				stats.lastHitOffset = offset;
			};
			increment_extended(extendedStats, offset, isFast);
			increment_extended(extendedColumnStats, offset, isFast);
			increment_extended(extendedStatsCourse, offset, isFast);
			increment_extended(extendedColumnStatsCourse, offset, isFast);
			UpdateFastSlowDisplay(g->gameplay, player, lane);
			lastOffsetColumnIdx = lane;

			SetTimeLapse(70 + lane, &g->timer1);
			return 1;
		}
		else if (gap <= g->gameplay.player[player].judgetime[2]) {
			g->gameplay.bmsobj_note[lane].noteVal = note.val;
			PlaySound(&g->audio, &g->gameplay.keysound[g->gameplay.bmsobj_note[lane].noteVal], g->audio.chnStageKey[note.stage], note.stage);
			note.active = 2;
			note.lnHeadFast = isFast;
			auto increment_extended = [](EXTENDEDPLAYERSTATS& stats, int offset, bool isFast) {
				isFast ? stats.fast++ : stats.slow++;
				stats.lastFastSlow = isFast ? 1 : 2;
				stats.lastHitOffset = offset;
			};
			increment_extended(extendedStats, offset, isFast);
			increment_extended(extendedColumnStats, offset, isFast);
			increment_extended(extendedStatsCourse, offset, isFast);
			increment_extended(extendedColumnStatsCourse, offset, isFast);
			UpdateFastSlowDisplay(g->gameplay, player, lane);
			lastOffsetColumnIdx = lane;
			return 1;
		}
		else if ((int)note.realTiming - timing < g->gameplay.player[player].judgetime[1]) {
			JudgeToScore(0, g, player, lane, 0);
			g->gameplay.bmsobj_note[lane].noteVal = note.val;
			PlaySound(&g->audio, &g->gameplay.keysound[g->gameplay.bmsobj_note[lane].noteVal], g->audio.chnStageKey[note.stage], note.stage);
			auto increment_extended = [](EXTENDEDPLAYERSTATS& stats) {
				stats.epr++;
				stats.lastFastSlow = 1;
			};
			increment_extended(extendedStats);
			increment_extended(extendedColumnStats);
			increment_extended(extendedStatsCourse);
			increment_extended(extendedColumnStatsCourse);
			UpdateFastSlowDisplay(g->gameplay, player, lane);
			return 1;
		}

		if (0 < g->gameplay.bmsobj_note[lane].noteVal && g->gameplay.bmsobj_note[lane].noteVal < SLOTS)
			PlaySound(&g->audio, &g->gameplay.keysound[g->gameplay.bmsobj_note[lane].noteVal], g->audio.chnStageKey[note.stage], note.stage);

		return 1;
	}

	else if (keypress == 2) {
		if ((int)note.realTiming_ln < timing && note.active > 0) {
			bool& isFast = note.lnHeadFast;
			if (note.active < 4) {
				ResetTimeLapse(70 + lane, &g->timer1);
			}
			else {
				ResetTimeLapse(70 + lane, &g->timer1);
				SetTimeLapse(50 + lane, &g->timer1);
			}
			JudgeToScore(note.active, g, player, lane, 0);
			auto increment_extended = [](EXTENDEDPLAYERSTATS& stats, bool isFast, int judge) {
				switch (judge) {
				case 5: isFast ? stats.epg++ : stats.lpg++; break;
				case 4: isFast ? stats.egr++ : stats.lgr++; break;
				case 3: isFast ? stats.egd++ : stats.lgd++; break;
				case 2: isFast ? stats.ebd++ : stats.lbd++; stats.cb++; break;
				}
				stats.noteCount++;
			};
			increment_extended(extendedStats, isFast, note.active);
			increment_extended(extendedColumnStats, isFast, note.active);
			increment_extended(extendedStatsCourse, isFast, note.active);
			increment_extended(extendedColumnStatsCourse, isFast, note.active);
			note.active = -1;
			g->gameplay.bmsobj_note[lane].note_count++;
			return 1;
		}
	}
	else if (keypress == 3 && note.active > 0) {
		bool& isFast = note.lnHeadFast;
		if (g->gameplay.player[player].judgetime[3] + timing < (int)note.realTiming_ln) {
			StopSound(&g->audio, &g->gameplay.keysound[g->gameplay.bmsobj_note[lane].noteVal]);
			ResetTimeLapse(70 + lane, &g->timer1);
			JudgeToScore(2, g, player, lane, 0);
			auto increment_extended = [](EXTENDEDPLAYERSTATS& stats, bool isFast) {
				isFast ? stats.ebd++ : stats.lbd++;
				stats.cb++;
				stats.noteCount++;
			};
			increment_extended(extendedStats, isFast);
			increment_extended(extendedColumnStats, isFast);
			increment_extended(extendedStatsCourse, isFast);
			increment_extended(extendedColumnStatsCourse, isFast);
		}
		else {
			ResetTimeLapse(70 + lane, &g->timer1);
			JudgeToScore(note.active, g, player, lane, 0);
			auto increment_extended = [](EXTENDEDPLAYERSTATS& stats, bool isFast, int judge) {
				switch (judge) {
				case 5: isFast ? stats.epg++ : stats.lpg++; break;
				case 4: isFast ? stats.egr++ : stats.lgr++; break;
				case 3: isFast ? stats.egd++ : stats.lgd++; break;
				case 2: isFast ? stats.ebd++ : stats.lbd++; stats.cb++; break;
				}
				stats.noteCount++;
			};
			increment_extended(extendedStats, isFast, note.active);
			increment_extended(extendedColumnStats, isFast, note.active);
			increment_extended(extendedStatsCourse, isFast, note.active);
			increment_extended(extendedColumnStatsCourse, isFast, note.active);
		}
		note.active = -1;
		g->gameplay.bmsobj_note[lane].note_count++;
	}

	return 1;
}

int ProcNoteOnTiming(game *g, int lane, int keypress, int timing, int player) {

	NoteStruct &note = g->gameplay.bmsobj_note[lane].notes[g->gameplay.bmsobj_note[lane].note_count];

	if (!(0 <= note.stage && note.stage < 5)) note.stage = 0;
	
	if (g->gameplay.bmsobj_note[lane].count == 0 || g->gameplay.bmsobj_note[lane].autoplay != 0) return 0;

	if (g->gameplay.bmsobj_note[lane].note_count == g->gameplay.bmsobj_note[lane].count && g->gameplay.bmsobj_note[lane].noteVal > 0) {
		if (keypress == 1) {
			PlaySound(&g->audio, &g->gameplay.keysound[g->gameplay.bmsobj_note[lane].noteVal], g->audio.chnStageKey[note.stage], note.stage);
		}
		return 0;
	}

	if (note.realTiming < note.realTiming_ln) 
		ProcLongnote(g, lane, keypress, timing, player);
	else 
		ProcSinglenote(g, lane, keypress, timing, player);

	return 1;
}

static void QuickRestart(game& game, bool newRandom) {
	game.procPhase = 0;
	game.procSelecter = SCENE_PLAY;
	game.gameplay.flag_retry = newRandom ? 0 : 1;
	game.gameplay.randomseed = newRandom ? 0 : game.gameplay.randomseed;

	if (game.gameplay.flag_retry == 0) ReleaseBGA(&game); // ugly place for this
	StopAllKeysound(&game);
}

void CenterDraw(DSTdraw &draw, const DSTdraw &hiterrorByTime) {
	draw.x = hiterrorByTime.x + (hiterrorByTime.w / 2) + (draw.w / 2);
	draw.y = hiterrorByTime.y;
}

static int DrawHitErrorForPlayer(game &g, skstruct &sk, Timer &T, int slot) {
	if (slot < 0 || slot >= 4) return 0;
	if (sk.src_HITERROR[slot].graphcount <= 0) return 0;

	auto hiterrorByTime = SetDSTdrawByTime(sk.dst_HITERROR[slot], GetTimeLapse(sk.dst_HITERROR[slot].timer, &T));

	auto offset = [&](double timing) -> int {
		return timing * hiterrorByTime.w / 400.0; /* bad range is 200ms on easy guage, so this should catch that */
	};

	constexpr auto fadeAlpha = [](int originalAlpha, int time, int fadeTime) -> int {
		return originalAlpha - (time * originalAlpha / fadeTime);
	};

	int player = (slot <= 1) ? slot : 0; /* slots 2/3 are DP data on player[0] */
	HITERRORDATA &hiterrorData = g.gameplay.player[player].hiterror;
	CircularBuffer<JudgeData> &notes = (slot == 2) ? hiterrorData.notes_dp_p1 :
	                                    (slot == 3) ? hiterrorData.notes_dp_p2 :
	                                    hiterrorData.notes;
	EMA &ema = (slot == 2) ? hiterrorData.ema_dp_p1 :
	           (slot == 3) ? hiterrorData.ema_dp_p2 :
	           hiterrorData.ema;

	AddDrawingBuffer_Image(&sk.drBuf, &sk.src_HITERROR[slot], &sk.dst_HITERROR[slot], &T);

	if (sk.src_HITERROR_CENTER.graphcount > 0) {
		for (int i = 0; i < sk.dst_HITERROR_CENTER.dstCount; ++i) {
			CenterDraw(sk.dst_HITERROR_CENTER.draw[i], hiterrorByTime);
		}
		AddDrawingBuffer_Image(&sk.drBuf, &sk.src_HITERROR_CENTER, &sk.dst_HITERROR_CENTER, &T);
	}

	/* Hiterror bars block */
	{
		double fadeTime = 0.75 * 1000;
		if (notes.size() > 50) fadeTime = notes.size() / 50.0 * 1000;

		double noteTimer = GetTimeLapse(142, &g.timer1);
		for (int i = 0; i < notes.size(); i++) {
			const JudgeData &jd = notes[i];
			SRCstruct *parentSRC = nullptr;
			DSTstruct *parentDST = nullptr;

			switch (jd.judge) {
			case Judgement::PGREAT:
				parentDST = &sk.dst_HITERROR_PGREAT;
				parentSRC = &sk.src_HITERROR_PGREAT;
				break;
			case Judgement::GREAT:
				parentDST = &sk.dst_HITERROR_GREAT;
				parentSRC = &sk.src_HITERROR_GREAT;
				break;
			case Judgement::GOOD:
				parentDST = &sk.dst_HITERROR_GOOD;
				parentSRC = &sk.src_HITERROR_GOOD;
				break;
			case Judgement::BAD:
				parentDST = &sk.dst_HITERROR_BAD;
				parentSRC = &sk.src_HITERROR_BAD;
				break;
			case Judgement::AIR_POOR:
			case Judgement::MISS_POOR:
				continue;
			}

			if (!parentSRC || parentSRC->graphcount <= 0) continue;

			DSTdraw parentDSTByTime = SetDSTdrawByTime(*parentDST, GetTimeLapse(parentDST->timer, &T));
			parentDSTByTime.a = fadeAlpha(parentDSTByTime.a, noteTimer - jd.timeHit, fadeTime);
			CenterDraw(parentDSTByTime, hiterrorByTime);

			int grh = parentSRC->timer == parentDST->timer ?
				parentSRC->grHandles[GetSRCcycleNow(*parentSRC, GetTimeLapse(parentSRC->timer, &T) - parentDST->draw->time)] :
				grh = parentSRC->grHandles[GetSRCcycleNow(*parentSRC, GetTimeLapse(parentSRC->timer, &T))];

			parentDSTByTime.x += offset(jd.offset);

			AddDrawingBuffer(&sk.drBuf, grh, &parentDSTByTime);
		}
	}

	if (sk.src_HITERROR_EMA.graphcount > 0) {
		for (int i = 0; i < sk.dst_HITERROR_EMA.dstCount; ++i) {
			CenterDraw(sk.dst_HITERROR_EMA.draw[i], hiterrorByTime);
		}
		AddDrawingBuffer_Object(&sk.drBuf, &sk.src_HITERROR_EMA, &sk.dst_HITERROR_EMA, &T, offset(ema.value), 0);
	}
	return 1;
}

int DrawHitError(game *g, skstruct *sk, Timer *T) {
	for (int slot = 0; slot < 4; ++slot)
		DrawHitErrorForPlayer(*g, *sk, *T, slot);
	return 1;
}

int ProcI_Play(game *g) {
	int timeLimit;
	double gameTime;

	DrawHPgauge(g);
	SoundGetCurrentTime(&g->audio, &g->gameplay.muon);

	if (GetTimeLapse(41, &g->timer1) > 0.0 && !g->config.play.m_isLunaris) {
		DrawNotes(g, &g->skstruct, &g->timer1, &g->config.play);
		DrawJudgeCombo(g, &g->skstruct, &g->timer1, &g->config.play);
		DrawHitError(g, &g->skstruct, &g->timer1);
	}
	else if (GetTimeLapse(41, &g->timer1) > 0.0 && g->config.play.m_isLunaris) {
		DrawLunaris(g);
		DrawJudgeCombo(g, &g->skstruct, &g->timer1, &g->config.play);
	}
	
	if (g->skstruct.dst_JUDGELINE[0].dstCount > 0) {
		AddDrawingBuffer_PlayArea(&g->skstruct.drBuf, &g->skstruct.src_JUDGELINE[PLAYER_1], &g->skstruct.dst_JUDGELINE[0], &g->timer1,
			(float)g->skstruct.adjust.note_x[PLAYER_1] + g->gameplay.nabeatsu_x, (float)g->skstruct.adjust.note_y[PLAYER_1] + GetLiftOffsetY(g->skstruct, g->config.play, PLAYER_1) + g->gameplay.nabeatsu_y, -1,
			(float)g->skstruct.adjust.size_x, (float)g->skstruct.adjust.size_y, 0);
	}
	if (g->skstruct.dst_JUDGELINE[1].dstCount > 0) {
		AddDrawingBuffer_PlayArea(&g->skstruct.drBuf, &g->skstruct.src_JUDGELINE[PLAYER_2], &g->skstruct.dst_JUDGELINE[1], &g->timer1,
			(float)g->skstruct.adjust.note_x[PLAYER_2] + g->gameplay.nabeatsu_x, (float)g->skstruct.adjust.note_y[PLAYER_2] + GetLiftOffsetY(g->skstruct, g->config.play, PLAYER_2) + g->gameplay.nabeatsu_y, -1,
			(float)g->skstruct.adjust.size_x, (float)g->skstruct.adjust.size_y, 0);
	}

	if( ((g->KeyInput.inputID[KEY_INPUT_ESCAPE] == 2 || (g->KeyInput.mouse_buttonR == 2 && !g->config.play.disableLeftClickExit) ) 
			|| (g->KeyInput.p1_buttonInput[12] == 2 && g->KeyInput.p1_buttonInput[13] == 2)
			|| (g->KeyInput.p2_buttonInput[12] == 2 && g->KeyInput.p2_buttonInput[13] == 2)
			|| (g->gameplay.player[PLAYER_1].totalnotes <= g->gameplay.player[PLAYER_1].note_current && (g->KeyInput.p1_buttonInput[13] == 2 || g->KeyInput.p1_buttonInput[12] == 2 || g->KeyInput.p2_buttonInput[13] == 2 || g->KeyInput.p2_buttonInput[12] == 2))) 
		&& g->procPhase == 1){
		SetTimeLapse(2, &g->timer1);
		g->procPhase = 2;
		g->gameplay.flag_closingPhase = 1;
		return 1;
	}

	auto proc_quickrestart = [](game& game) {
		if (game.gameplay.replay.status == 2 || game.gameplay.player[PLAYER_1].totalnotes <= game.gameplay.player[PLAYER_1].note_current || game.config.play.m_isLunaris) return;
		if ((game.gameplay.courseType == 0 || game.gameplay.courseType == 2) && game.gameplay.courseStageNow != 0) return;
		if (game.KeyInput.p1_buttonInput[12] == 1 || game.KeyInput.p2_buttonInput[12] == 1) return QuickRestart(game, true);
		if (game.KeyInput.p1_buttonInput[13] == 1 || game.KeyInput.p2_buttonInput[13] == 1) return QuickRestart(game, false);
	};

	if (g->procPhase == 2) {
		timeLimit = g->skstruct.fadeout;
		gameTime = GetTimeLapse(2, &g->timer1);
		if (timeLimit < gameTime || timeLimit == 0) g->procSelecter = SCENE_RESULT;
		proc_quickrestart(*g);
	}
	else if (g->procPhase == 3) {
		timeLimit = g->skstruct.close;
		gameTime = GetTimeLapse(3, &g->timer1);
		if (timeLimit < gameTime || timeLimit == 0) g->procSelecter = SCENE_RESULT;
		proc_quickrestart(*g);
	}
	return 1;
}

#define POLLGAP 2
int ProcGame(game *g) {

	double oldt142;

	if (GetTimeWrap() < g->gameplay.timetick + POLLGAP) return 1; //pollrate 500 -> 1000
	g->gameplay.timetick = GetTimeWrap();
	if (GetTimeLapse(160, &g->timer1) < 0.0 && g->is_starter == 0 && g->gameplay.isPreviewLoad == 0) {
		SetTimeLapse(160, &g->timer1);
		PlaySound(&g->audio,&g->gameplay.muon,g->audio.chnBgm,-1);
		ResetPressCount(&g->KeyInput);
	}
	g->gameplay.procGameCallCount++;
	SoundGetCurrentTime(&g->audio, &g->gameplay.muon); //anti cheat
	bool fx = false;
	double t142 = GetTimeLapse(142, &g->timer1);
	double t41 = GetTimeLapse(41, &g->timer1);

	//TEST:
	g->timer1.GAPtick++;
	if (t41 - g->timer1.GAPclock > POLLGAP) {
		g->timer1.GAPcount++;
		g->timer1.avgOnlyGAP = ((g->timer1.avgOnlyGAP * ((double)g->timer1.GAPcount - 1.0)) + (t41 - g->timer1.GAPclock) * 1.0) / (double)g->timer1.GAPcount;
	}
	g->timer1.maxGAP = (t41 - g->timer1.GAPclock > g->timer1.maxGAP) ? (t41 - g->timer1.GAPclock) : g->timer1.maxGAP;
	if (t41 > 0) g->timer1.avgGAP = t41 / (double)g->timer1.GAPtick;
	g->timer1.GAPclock = t41;
	//TEST END

	for (int i = 0; i < 5; i++) {
		if (g->gameplay.fadeinSOUNDstart[i] > 0) {
			if (g->gameplay.fadeinSOUNDend[i] > 0 && g->gameplay.fadeinSOUNDstart[i] - 100 <= t41 && t41 <= g->gameplay.fadeinSOUNDend[i] + 100) {
				double vol = ChangeValueByTime(0.0, 1.0, g->gameplay.fadeinSOUNDstart[i], g->gameplay.fadeinSOUNDend[i], t41, 0);
				g->audio.param.stageBgmVolume[i] = vol;
				g->audio.param.stageKeyVolume[i] = vol;
				fx = true;
			}
		}

		if (g->gameplay.fadeoutSOUNDstart[i] > 0) {
			if (g->gameplay.fadeoutSOUNDstart[i] > 0 && g->gameplay.fadeoutSOUNDend[i] > 0 && g->gameplay.fadeoutSOUNDstart[i] - 100 <= t41 && t41 <= g->gameplay.fadeoutSOUNDend[i] + 100) {
				double vol = ChangeValueByTime(1.0, 0.0, g->gameplay.fadeoutSOUNDstart[i], g->gameplay.fadeoutSOUNDend[i], t41, 0);
				g->audio.param.stageBgmVolume[i] = vol;
				g->audio.param.stageKeyVolume[i] = vol;
				fx = true;
			}
		}
	}
	if (fx) ApplySoundFX(&g->audio, 0, false);

	for (int i = 0; i < 5; i++) {
		if (g->gameplay.fadeinBGAstart[i] > 0 && g->gameplay.fadeinBGAend[i] > 0 && g->gameplay.fadeinBGAstart[i] - 100 <= t41 && t41 <= g->gameplay.fadeinBGAend[i] + 100) {
			g->gameplay.bgaMixer[i] = ChangeValueByTime(0.0, 100.0, g->gameplay.fadeinBGAstart[i], g->gameplay.fadeinBGAend[i], t41, 0);
		}
		if (g->gameplay.fadeoutBGAstart[i] > 0 && g->gameplay.fadeoutBGAend[i] > 0 && g->gameplay.fadeoutBGAstart[i] - 100 <= t41 && t41 <= g->gameplay.fadeoutBGAend[i] + 100) {
			g->gameplay.bgaMixer[i] = ChangeValueByTime(100.0, 0.0, g->gameplay.fadeoutBGAstart[i], g->gameplay.fadeoutBGAend[i], t41, 0);
		}
	}
		
	while (true) {
		int gaugeType[PLAYER_MAX] = { g->gameplay.player[PLAYER_1].gaugeType, g->gameplay.player[PLAYER_2].gaugeType };
		if (g->gameplay.bmsobj.notes[g->gameplay.bmsobj.note_count].realTiming >= t142 || g->gameplay.bpmChangedBmstime >= 0) {
			SoundGetCurrentTime(&g->audio, &g->gameplay.muon); //anti cheat
			t142 = GetTimeLapse(142, &g->timer1);
			if (g->gameplay.isPreviewLoad == 0) {
				ReactInput(g);
			}

			if (g->is_starter || (g->procSelecter == SCENE_PLAY && g->procPhase != 2 && g->procPhase != 3)) {
				if ((g->gameplay.player[PLAYER_1].HP[gaugeType[PLAYER_1]] >= 2.0 || g->config.play.battle == OPTION_BATTLE_BATTLE) && (g->gameplay.player[PLAYER_1].HP[gaugeType[PLAYER_1]] >= 2.0 || g->gameplay.player[PLAYER_2].HP[gaugeType[PLAYER_2]] >= 2.0 || g->config.play.battle != OPTION_BATTLE_BATTLE) || g->gameplay.isPreviewLoad) {

					if (g->gameplay.isAutoplay == 0 && !g->config.play.m_isLunaris && g->gameplay.isPreviewLoad == 0) {
						oldt142 = t142;
						if (g->gameplay.bpmChangedRealtime > 0) {
							t142 = g->gameplay.bpmChangedRealtime * 2 - t142;
						}

						for (int i = 0; i < 10; i++) {
							ProcNoteOnTiming(g, i, g->KeyInput.p1_buttonInput[i], t142, 0);
						}
						if (g->gameplay.ghostBattle == 0) {
							for (int i = 10; i < 20; i++) {
								ProcNoteOnTiming(g, i, g->KeyInput.p2_buttonInput[i - 10], t142, g->config.play.battle == OPTION_BATTLE_BATTLE);
							}
						}
						if (g->gameplay.bpmChangedRealtime > 0) {
							t142 = oldt142;
						}
					}

					if (!g->config.play.m_isLunaris && g->gameplay.isAutoplay == 0 && g->gameplay.replay.status != 2 && g->config.play.autojudge > 0 && g->config.play.battle != OPTION_BATTLE_BATTLE && g->gameplay.autojudge_midcount > 9) {

						if (g->gameplay.autojudge_midsum > 0) g->config.play.judgetiming++;
						else if (g->gameplay.autojudge_midsum < 0) g->config.play.judgetiming--;

						g->gameplay.autojudge_midcount = 0;
						g->gameplay.autojudge_midsum = 0;
					}

					for (int p : { PLAYER_1, PLAYER_2 }) {
						if (g->gameplay.player[p].HP_unk != g->gameplay.player[p].HP[gaugeType[p]]) {
							g->gameplay.player[p].HP_old = g->gameplay.player[p].HP_print;
							g->gameplay.player[p].time_oldHP = GetTimeWrap();
							g->gameplay.player[p].time_newHP = (int)GetTimeWrap() + abs((int)(g->gameplay.player[p].HP_old - g->gameplay.player[p].HP[gaugeType[p]])) * 10;
						}
						g->gameplay.player[p].HP_unk = g->gameplay.player[p].HP[gaugeType[p]];
						if (g->gameplay.player[p].score != g->gameplay.player[p].score_unk) {
							g->gameplay.player[p].score_old = g->gameplay.player[p].score_print;
							g->gameplay.player[p].time_oldScore = GetTimeWrap();
							g->gameplay.player[p].time_newScore = GetTimeWrap() + 500;
						}
						g->gameplay.player[p].score_unk = g->gameplay.player[p].score;

						g->gameplay.player[p].HP_print = ChangeValueByTime(g->gameplay.player[p].HP_old, g->gameplay.player[p].HP[gaugeType[p]], g->gameplay.player[p].time_oldHP, g->gameplay.player[p].time_newHP, GetTimeWrap(), 0);
						g->gameplay.player[p].score_print = ChangeValueByTime(g->gameplay.player[p].score_old, g->gameplay.player[p].score, g->gameplay.player[p].time_oldScore, g->gameplay.player[p].time_newScore, GetTimeWrap(), 0);
					}

					LogGraphPlayData(&g->gameplay.statgraph[PLAYER_1], &g->gameplay.player[PLAYER_1], t142, g->gameplay.song_runtime);
					if (g->config.play.battle == OPTION_BATTLE_BATTLE || g->gameplay.ghostBattle) LogGraphPlayData(&g->gameplay.statgraph[PLAYER_2], &g->gameplay.player[PLAYER_2], t142, g->gameplay.song_runtime);

					LogGraphData(&g->gameplay.rategraph[0], g->gameplay.highScore.rate, t142, g->gameplay.song_runtime);
					LogGraphData(&g->gameplay.rategraph[1], g->gameplay.targetScore.rate, t142, g->gameplay.song_runtime);

					if (g->gameplay.isAutoplay == 0 && g->is_starter == 0 && g->gameplay.isPreviewLoad == 0) {
						int t160 = GetTimeLapse(160, &g->timer1);
						if (t160 >= 5000) {
							g->gameplay.delayCheckCount++;

							if (SoundGetCurrentTime(&g->audio, &g->gameplay.muon) / g->gameplay.freqSpeedMultiplier - t160 >= 800.0 || (uint)g->gameplay.muon.length <= 6000) {
								g->gameplay.delayDetectedCount++;
							}
							SetTimeLapse(160, &g->timer1);
							PlaySound(&g->audio, &g->gameplay.muon, g->audio.chnBgm, -1);
						}
					}
					return 1;
				}
				else {
					SetTimeLapse(3, &g->timer1);
					g->procPhase = 3;
					for (int i = 0; i < SLOTS; i++) {
						StopSound(&g->audio, &g->gameplay.keysound[i]);
					}
					if (g->rec.recMode == 2) {
						RecordFadeout(&g->audio, GetTimeWrap(), 10.0);
					}
					PlaySound(&g->audio, &g->audio.sysSound.stop, g->audio.chnBgm, -1);
				}
			}
			break;
		}

		int op = g->gameplay.bmsobj.notes[g->gameplay.bmsobj.note_count].op;
		int val = g->gameplay.bmsobj.notes[g->gameplay.bmsobj.note_count].val;
		int stage = g->gameplay.bmsobj.notes[g->gameplay.bmsobj.note_count].stage;
		if (op < 50) {
			switch (op) {
			case -1: break; // HACK: don't go out of bounds when g->gameplay.bmsobj.count is 0 on chart loading error
			case 1:
				if (g->rec.recMode != 2) {
					PlaySound(&g->audio, &g->gameplay.keysound[val], g->audio.chnStageBgm[stage], stage);
				}
				break;
			case 2:
				g->timer1.clock[140] = 0.0;
				g->timer1.Rhythm = 0.0;
				break;
			case 3:
			case 8:
				g->gameplay.BPM = abs(val);
				if (val < 0) {
					g->gameplay.bpmChangedBmstime = RealTimeToBMSTime(&g->gameplay, (double)g->config.play.judgetiming + GetTimeLapse(41, &g->timer1));
					g->gameplay.bpmChangedRealtime = t142;
				}
				break;
			case 4:
				SetPlaySpeedRateMovieToGraph(g->gameplay.bgaHandle[val], g->gameplay.freqSpeedMultiplier);
				if (g->gameplay.courseType == 1) {
					g->gameplay.courseBgaLayer1[stage] = val;
					g->gameplay.isBgaPlaying = 1;
					if (1 <= val && val < SLOTS - 1) {
						SeekMovieToGraph(g->gameplay.bgaHandle[val], 0);
						if (val == 1295 && g->gameplay.bgaHandle[1295] != -1 && g->gameplay.soundonly) {
							PlayMovieToGraph(g->gameplay.bgaHandle[1295], 3, 0);
						}
						else {
							PlayMovieToGraph(g->gameplay.bgaHandle[val], 1, 0);
						}
						g->gameplay.courseLayer1ChangeTime[stage] = GetTimeWrap();
						SetMovieVolumeToGraph(0, g->gameplay.bgaHandle[val]);
					}
				}
				else {
					g->gameplay.bgaLayer1 = val;
					g->gameplay.isBgaPlaying = 1;
					if (1 <= val && val < SLOTS - 1) {
						SeekMovieToGraph(g->gameplay.bgaHandle[val], 0);
						if (val == 1295 && g->gameplay.bgaHandle[1295] != -1 && g->gameplay.soundonly) {
							PlayMovieToGraph(g->gameplay.bgaHandle[1295], 3, 0);
						}
						else {
							PlayMovieToGraph(g->gameplay.bgaHandle[val], 1, 0);
						}
						g->gameplay.layer1ChangeTime = GetTimeWrap();
						SetMovieVolumeToGraph(0, g->gameplay.bgaHandle[val]);
					}
				}
				break;
			case 5:
			case 9:
				break;
			case 6:
				if (g->gameplay.courseType == 1) {
					g->gameplay.courseMissLayer[stage] = val;
					g->gameplay.isBgaPlaying = 1;
				}
				else {
					g->gameplay.missLayer = val;
					g->gameplay.isBgaPlaying = 1;
				}
				break;
			case 7:
				SetPlaySpeedRateMovieToGraph(g->gameplay.bgaHandle[val], g->gameplay.freqSpeedMultiplier);
				if (g->gameplay.courseType == 1) {
					g->gameplay.courseBgaLayer2[stage] = val;
					g->gameplay.isBgaPlaying = 1;
					if (1 <= val && val < SLOTS - 1) {
						SeekMovieToGraph(g->gameplay.bgaHandle[val], 0);
						PlayMovieToGraph(g->gameplay.bgaHandle[val], 1, 0);
						g->gameplay.courseLayer2ChangeTime[stage] = GetTimeWrap();
						SetMovieVolumeToGraph(0, g->gameplay.bgaHandle[val]);
					}
				}
				else {
					g->gameplay.bgaLayer2 = val;
					g->gameplay.isBgaPlaying = 1;
					if (1 <= val && val < SLOTS - 1) {
						SeekMovieToGraph(g->gameplay.bgaHandle[val], 0);
						PlayMovieToGraph(g->gameplay.bgaHandle[val], 1, 0);
						g->gameplay.layer2ChangeTime = GetTimeWrap();
						SetMovieVolumeToGraph(0, g->gameplay.bgaHandle[val]);
					}
				}
				break;
			case 10:
			case 11:
			case 12:
			case 13:
			case 14:
			case 15:
			case 16:
			case 17:
			case 18:
			case 19:
			case 20:
			case 21:
			case 22:
			case 23:
			case 24:
			case 25:
			case 26:
			case 27:
			case 28:
			case 29:
				if ((g->gameplay.isAutoplay == 0 && !g->config.play.m_isLunaris && g->gameplay.isPreviewLoad == 0) || val <= 0) {
					if (g->gameplay.bmsobj_note[op - 10].autoplay && val > 0) {
						PlaySound(&g->audio, &g->gameplay.keysound[val], g->audio.chnStageKey[stage], stage);
						g->gameplay.bmsobj_note[op - 10].noteVal = val;
					}
				}
				else {
					PlaySound(&g->audio, &g->gameplay.keysound[val], g->audio.chnStageKey[stage], stage);
					g->gameplay.bmsobj_note[op - 10].noteVal = val;
					if (g->config.play.m_isLunaris) {
						g->gameplay.player[PLAYER_1].note_current++;
						g->gameplay.player[PLAYER_1].note_current2++;
					}
				}
				break;
			default:
				g->gameplay.bmsobj_note[op - 30].noteVal = val;
			}
		}
		else if (op == 1001) { //NONSTOP MIX #RANK

			switch (val) {
			case 0:
				g->gameplay.player[PLAYER_1].judgetime[5] = 12;
				g->gameplay.player[PLAYER_1].judgetime[4] = 24;
				g->gameplay.player[PLAYER_1].judgetime[3] = 60;
				g->gameplay.player[PLAYER_1].judgetime[2] = 200;
				g->gameplay.player[PLAYER_1].judgetime[1] = 1000;
				break;
			case 1:
				g->gameplay.player[PLAYER_1].judgetime[5] = 15;
				g->gameplay.player[PLAYER_1].judgetime[4] = 30;
				g->gameplay.player[PLAYER_1].judgetime[3] = 80;
				g->gameplay.player[PLAYER_1].judgetime[2] = 200;
				g->gameplay.player[PLAYER_1].judgetime[1] = 1000;
				break;
			default:
				g->gameplay.player[PLAYER_1].judgetime[5] = 18;
				g->gameplay.player[PLAYER_1].judgetime[4] = 40;
				g->gameplay.player[PLAYER_1].judgetime[3] = 100;
				g->gameplay.player[PLAYER_1].judgetime[2] = 200;
				g->gameplay.player[PLAYER_1].judgetime[1] = 1000;
				break;
			case 3:
				g->gameplay.player[PLAYER_1].judgetime[5] = 21;
				g->gameplay.player[PLAYER_1].judgetime[4] = 60;
				g->gameplay.player[PLAYER_1].judgetime[3] = 120;
				g->gameplay.player[PLAYER_1].judgetime[2] = 200;
				g->gameplay.player[PLAYER_1].judgetime[1] = 1000;
				break;
			}
			if (g->config.play.m_gambol == 1) {
				g->gameplay.player[PLAYER_1].judgetime[5] = 12;
				g->gameplay.player[PLAYER_1].judgetime[4] = 24;
				g->gameplay.player[PLAYER_1].judgetime[3] = 60;
				g->gameplay.player[PLAYER_1].judgetime[2] = 200;
				g->gameplay.player[PLAYER_1].judgetime[1] = 1000;
			}
			else if (g->config.play.m_gambol == 2) {
				g->gameplay.player[PLAYER_1].judgetime[5] = 12;
				g->gameplay.player[PLAYER_1].judgetime[4] = 12;
				g->gameplay.player[PLAYER_1].judgetime[3] = 12;
				g->gameplay.player[PLAYER_1].judgetime[2] = 200;
				g->gameplay.player[PLAYER_1].judgetime[1] = 1000;
			}
		}
		else if (op == 1002 && stage < 10) {
			g->gameplay.courseStageNow = stage;
			CSTR tmp;

			if (stage + 1 == g->sSelect.bmsList[g->sSelect.cur_song].courseStageCount) {
				cstrSprintf(&tmp, "%s", g->sSelect.bmsList[g->sSelect.cur_song].courseTitle[stage].body);
			}
			else {
				cstrSprintf(&tmp, "%s", g->sSelect.bmsList[g->sSelect.cur_song].courseTitle[stage].body);
			}
			SetObjectString(10, tmp, g->txtStruct.objectStr);
		}

		g->gameplay.bmsobj.note_count++;

		if (g->gameplay.bmsobj.count <= g->gameplay.bmsobj.note_count && g->gameplay.replay.status != 2) {
			break;
		}
		if (g->gameplay.song_runtime < t142) {
			ErrorLogFmtAdd("endtime\n");
			break;
		}
		if (g->is_starter) {
			if (g->KeyInput.inputID[KEY_INPUT_ESCAPE] == 2 || (g->KeyInput.p1_buttonInput[12] == 2 && g->KeyInput.p1_buttonInput[13] == 2)) {
				for (int i = 0; i < SLOTS; i++) {
					StopSound(&g->audio, &g->gameplay.keysound[i]);
				}
				break;
			}
		}

		if (g->is_starter == 0) {
			if (g->procSelecter != SCENE_PLAY || g->procPhase == 2 || g->procPhase == 3) {
				break;
			}
		}
		
		if ((g->gameplay.player[PLAYER_1].HP[gaugeType[PLAYER_1]] < 2.0 && g->config.play.battle != OPTION_BATTLE_BATTLE && g->gameplay.ghostBattle == 0) || (g->gameplay.player[PLAYER_1].HP[gaugeType[PLAYER_1]] < 2.0 && g->gameplay.player[PLAYER_2].HP[gaugeType[PLAYER_2]] < 2.0 && (g->config.play.battle == OPTION_BATTLE_BATTLE || g->gameplay.ghostBattle)) && (g->gameplay.isPreviewLoad == 0)) {
			SetTimeLapse(3, &g->timer1);
			g->procPhase = 3;
			for (int i = 0; i < SLOTS; i++) {
				StopSound(&g->audio, &g->gameplay.keysound[i]);
			}
			if (g->rec.recMode == 2) {
				RecordFadeout(&g->audio, GetTimeWrap(), 10.0);
			}
			PlaySound(&g->audio, &g->audio.sysSound.stop, g->audio.chnBgm, -1);
			break;
		}
	}

	if (g->gameplay.isAutoplay == 0 && !g->config.play.m_isLunaris && g->gameplay.isPreviewLoad == 0) {
		oldt142 = t142;
		if (g->gameplay.bpmChangedRealtime > 0) {
			t142 = g->gameplay.bpmChangedRealtime * 2 - t142;
		}

		for (int i = 0; i < 10; i++) {
			ProcNoteOnTiming(g, i, g->KeyInput.p1_buttonInput[i], t142, 0);
		}
		if (g->gameplay.ghostBattle == 0) {
			for (int i = 10; i < 20; i++) {
				ProcNoteOnTiming(g, i, g->KeyInput.p2_buttonInput[i - 10], t142, g->config.play.battle == OPTION_BATTLE_BATTLE);
			}
		}
		if (g->gameplay.bpmChangedRealtime > 0) {
			t142 = oldt142;
		}
	}

	if (g->procSelecter != SCENE_SELECT) {
		if (g->is_recordmode == 0 || g->rec.recMode == 2) {
			ReactInput(g);
			int gaugeType[PLAYER_MAX] = { g->gameplay.player[PLAYER_1].gaugeType, g->gameplay.player[PLAYER_2].gaugeType };
			for (int p : { PLAYER_1, PLAYER_2 }) {
				if (g->gameplay.player[p].HP_unk != g->gameplay.player[p].HP[gaugeType[p]]) {
					g->gameplay.player[p].HP_old = g->gameplay.player[p].HP_print;
					g->gameplay.player[p].time_oldHP = GetTimeWrap();
					g->gameplay.player[p].time_newHP = (int)GetTimeWrap() + abs((int)(g->gameplay.player[p].HP_old - g->gameplay.player[p].HP[gaugeType[p]])) * 10;
				}
				g->gameplay.player[p].HP_unk = g->gameplay.player[p].HP[gaugeType[p]];
				if (g->gameplay.player[p].score != g->gameplay.player[p].score_unk) {
					g->gameplay.player[p].score_old = g->gameplay.player[p].score_print;
					g->gameplay.player[p].time_oldScore = GetTimeWrap();
					g->gameplay.player[p].time_newScore = GetTimeWrap() + 500;
				}
				g->gameplay.player[p].score_unk = g->gameplay.player[p].score;

				g->gameplay.player[p].HP_print = ChangeValueByTime(g->gameplay.player[p].HP_old, g->gameplay.player[p].HP[gaugeType[p]], g->gameplay.player[p].time_oldHP, g->gameplay.player[p].time_newHP, GetTimeWrap(), 0);
				g->gameplay.player[p].score_print = ChangeValueByTime(g->gameplay.player[p].score_old, g->gameplay.player[p].score, g->gameplay.player[p].time_oldScore, g->gameplay.player[p].time_newScore, GetTimeWrap(), 0);
			}

			LogGraphPlayData(&g->gameplay.statgraph[PLAYER_1], &g->gameplay.player[PLAYER_1], t142, g->gameplay.song_runtime);
			if(g->config.play.battle == OPTION_BATTLE_BATTLE)
				LogGraphPlayData(&g->gameplay.statgraph[PLAYER_2], &g->gameplay.player[PLAYER_2], t142, g->gameplay.song_runtime);
			LogGraphData(&g->gameplay.rategraph[0], g->gameplay.highScore.rate, t142, g->gameplay.song_runtime);
			LogGraphData(&g->gameplay.rategraph[1], g->gameplay.targetScore.rate, t142, g->gameplay.song_runtime);
			if (g->procPhase == 1) {
				SetTimeLapse(2, &g->timer1);
				g->procPhase = 2;
			}
			for (int p : { PLAYER_1, PLAYER_2 }) {
				if (g->gameplay.player[p].totalnotes > g->gameplay.player[p].note_current) {
					for (int gauge = 0; gauge < 6; gauge++)
						g->gameplay.player[p].HP[gauge] = 0;
				}
			}
			LogGraphPlayerDataToEnd(&g->gameplay.statgraph[PLAYER_1], &g->gameplay.player[PLAYER_1]);
			if(g->config.play.battle == OPTION_BATTLE_BATTLE)
				LogGraphPlayerDataToEnd(&g->gameplay.statgraph[PLAYER_2], &g->gameplay.player[PLAYER_2]);
			for (int i = g->gameplay.rategraph[0].cursor; i < 1000; i++) {
				g->gameplay.rategraph[0].val[i] = g->gameplay.highScore.rate;
			}
			for (int i = g->gameplay.rategraph[1].cursor; i < 1000; i++) {
				g->gameplay.rategraph[1].val[i] = g->gameplay.targetScore.rate;
			}

			if (g->gameplay.player[PLAYER_1].totalnotes > 0 && g->config.play.battle == OPTION_BATTLE_OFF) {
				if (g->gameplay.targetType == 1) 
					g->gameplay.highScore.SetScore(&g->gameplay.player[PLAYER_2], 1);
				else if (g->gameplay.targetType == 2) 
					g->gameplay.targetScore.SetScore(&g->gameplay.player[PLAYER_2], 1);
			}
			g->gameplay.flag_threadExist = 0;
			g->gameplay.flag_gameinput = 0;
			if (g->is_starter) {
				g->po4_23da8 = 1;
				g->po4flagSceneStart = 1;
				if (g->gameplay.isAutoplay == 0 && g->config.play.autojudge == 0 && g->gameplay.player[PLAYER_1].exscore > 0) {
					SetTimeLapse(411, &g->timer1);
					g->gameplay.player[PLAYER_1].clearType = 1;
					if(g->gameplay.player[PLAYER_1].totalnotes == g->gameplay.player[PLAYER_1].max_combo)
						g->gameplay.player[PLAYER_1].clearType = 5;
					else if (g->gameplay.player[PLAYER_1].note_current == g->gameplay.player[PLAYER_1].totalnotes && g->gameplay.player[PLAYER_1].HP[gaugeType[PLAYER_1]] >= 80.0) {
						//if(g->gameplay.player[PLAYER_1].judgecount[2] + g->gameplay.player[PLAYER_1].judgecount[1] < 10) //TOFIX: BP under 10 is considered as hard clear, but not working. now, do we want it? // it's starter mode or plugout4 code, don't mind it
						//	g->gameplay.player[PLAYER_1].clearType = 4;
						g->gameplay.player[PLAYER_1].clearType = 3;
					}
				}
				else {
					ResetTimeLapse(41, &g->timer1);
					ResetTimeLapse(140, &g->timer1);
					SetTimeLapse(412, &g->timer1);
					g->po4sceneFadeout = g->skstruct.event_FADEOUT[5];
					g->po4sceneTimerID = 412;
					g->po4nextProc = 5;
					g->po4sceneTimerIDNext = 404;
					g->po4flagSceneEnd = 1;
					g->po4procSelecter = 12;
					g->po4flagSceneStart = 1;
				}
			}
			if (g->gameplay.muon.load) {
				StopSound(&g->audio, &g->gameplay.muon);
			}

			return -1;
		}
		SetTimeLapse(2, &g->timer1);
		g->procPhase = 2;
		g->gameplay.flag_threadExist = 0;
		g->gameplay.flag_gameinput = 0;
	}

	return 1;
}

void ProcGameThread(game *g) {

	g->gameplay.flag_threadExist = 1;
	g->gameplay.flag_closingPhase = 0;
	
	while (g->procPhase == 0) {
		std::this_thread::sleep_for(std::chrono::milliseconds(16));
		if (g->gameplay.flag_closingPhase) {
			g->gameplay.flag_threadExist = 0;
			return;
		}
	}

	if (g->gameplay.flag_retry == 0 && g->config.system.isablebmsthread == 0) {
		g->gameplay.bmsResourceLoaded = 0;
		g->gameplay.flag_closingPhase = 0;
		LoadBmsResource(&g->gameplay, g->sSelect.metaSelected.filepath, &g->audio, &g->config, &g->sSelect.metaSelected, g->skstruct.flag_BGA, g->skstruct.flag_flip, 0, false);
	}
	g->gameplay.bmsResourceLoaded = 1;

	while (GetTimeLapse(0, &g->timer1) < g->skstruct.loadstart + g->skstruct.loadend) {
		std::this_thread::sleep_for(std::chrono::milliseconds(16));
		if (g->gameplay.flag_closingPhase) {
			g->gameplay.flag_threadExist = 0;
			return;
		}
	}

	SetTimeLapse(40, &g->timer1);

	while (GetTimeLapse(40,&g->timer1) < g->skstruct.playstart 
		|| g->KeyInput.inputID[2] || g->KeyInput.inputID[3] || g->KeyInput.inputID[4] || g->KeyInput.inputID[5] || g->KeyInput.inputID[6] || g->KeyInput.inputID[7] || g->KeyInput.inputID[8] || g->KeyInput.inputID[9]	|| g->KeyInput.inputID[11] 
		|| g->KeyInput.p1_buttonInput[12] || g->KeyInput.p1_buttonInput[13] || g->KeyInput.p2_buttonInput[12] || g->KeyInput.p2_buttonInput[13]) {

		std::this_thread::sleep_for(std::chrono::milliseconds(16));
		ReactInput(g);
		if (g->gameplay.flag_closingPhase) {
			g->gameplay.flag_threadExist = 0;
			return;
		}
	}

	SetTimeLapse(41, &g->timer1);
	SetTimeLapse(142, &g->timer1);

	//TEST:
	g->timer1.GAPtick = 0;
	g->timer1.GAPclock = 0;
	g->timer1.maxGAP = 0;
	g->timer1.avgGAP = 0;
	g->timer1.GAPcount = 0;
	g->timer1.avgOnlyGAP = 0;
	//TEST END

	if (g->is_recordmode) {
		g->rec.RefreshCurFrame();
	}

	if (g->rec.recMode == 2) {
		ErrorLogFmtAdd("リプレイ録画なので、あらかじめBGMのみmixします\n");
		double recordnow = GetTimeWrap();
		
		//didn't check
		for (int i = 0; i < g->gameplay.bmsobj.count; i++) {
			double len = 0;
			if (g->gameplay.bmsobj.notes[i].op == 1 || (10 <= g->gameplay.bmsobj.notes[i].op && g->gameplay.bmsobj.notes[i].op < 30)) {
				if (i + 1 < g->gameplay.bmsobj.count) {
					double endtime = g->gameplay.keysound[(int)g->gameplay.bmsobj.notes[i].val].length;
					if ((int)endtime < 0) {
						endtime += 4294967296.0;
					}
					endtime += g->gameplay.bmsobj.notes[i].realTiming;

					for (int j = i + 1; j < g->gameplay.bmsobj.count; j++) {
						if (endtime <= g->gameplay.bmsobj.notes[j].realTiming) break;

						if (g->gameplay.bmsobj.notes[j].op == 1) {

							if ((int)g->gameplay.bmsobj.notes[i].val == (int)g->gameplay.bmsobj.notes[j].val) {
								len = g->gameplay.bmsobj.notes[j].realTiming - g->gameplay.bmsobj.notes[i].realTiming;
								if (len == 0) len = -1.0;
								break;
							}
						}
					}
				}
				RecordSound(&g->audio, &g->gameplay.keysound[(int)g->gameplay.bmsobj.notes[i].val], g->gameplay.bmsobj.notes[i].realTiming, len);
			}
		}
	}

	int gauge = g->gameplay.player[PLAYER_1].gaugeType;
	if (gauge == 1 || gauge == 2 || gauge == 4 || gauge == 5) {
		SetTimeLapse(44, &g->timer1);
	}
	gauge = g->gameplay.player[PLAYER_2].gaugeType;
	if (gauge == 1 || gauge == 2 || gauge == 4 || gauge == 5) {
		SetTimeLapse(45, &g->timer1);
	}

	GetTimeWrap();
	if (g->gameplay.replay.status == 2) {
		InitInputStructure2(&g->KeyInput);
	}

	g->gameplay.flag_gameinput = 1;
	if (g->config.system.thread) {
		g->gameplay.flag_threadDoingProcGame = 1;
		do {
			if (g->procPhase != 1) break;
		} while(ProcGame(g) != -1);
		g->gameplay.flag_threadDoingProcGame = 0;
	}
	g->gameplay.flag_threadExist = 0;
}

int ProcB_Play(game* g, sqlite3* sql) {
	if (g->gameplay.courseType == 0 || g->gameplay.courseType == 2) {
		SONGDATA sd;
		GetSongData(g->sSelect.bmsList[g->sSelect.cur_song].courseHash[g->gameplay.courseStageNow], &sd, sql, &g->sSelect);
		SetObjectString(10, sd.title, g->txtStruct.objectStr);
		SetObjectString(11, sd.subtitle, g->txtStruct.objectStr);
		SetObjectString(12, sd.fulltitle, g->txtStruct.objectStr);
		SetObjectString(13, sd.genre, g->txtStruct.objectStr);
		SetObjectString(14, sd.artist, g->txtStruct.objectStr);
		SetObjectString(15, sd.subartist, g->txtStruct.objectStr);
	}
	g->skstruct.flag_flip = false;
	if (g->gameplay.replay.status == 2 || g->config.play.replay == 0) {
		if (g->gameplay.replay.status == 1) {
			AllocReplayBuffer(&g->gameplay.replay);
			AddReplayDataHeader(&g->config.play, &g->gameplay.replay, &g->audio, &g->gameplay);
		}
		else if (g->gameplay.replay.status == 2) {
			int flagLoadSuccess;
			if (g->sSelect.bmsList[g->sSelect.cur_song].courseType == 0 || g->sSelect.bmsList[g->sSelect.cur_song].courseType == 2) {
				flagLoadSuccess = LoadReplayFileCourse(&g->gameplay.replay, g->sSelect.bmsList[g->sSelect.cur_song].hash, g->gameplay.courseStageNow, g->config.player.id);
			}
			else {
				flagLoadSuccess = LoadReplayFile(&g->gameplay.replay, g->sSelect.bmsList[g->sSelect.cur_song].hash, g->config.player.id);
			}
			if (flagLoadSuccess == -1 && g->rec.recMode == 2 && g->is_recordmode) return 0;
			SetReplayConfig(&g->gameplay.replay, g, &g->audio, &g->gameplay, &g->KeyInput, &g->timer1);
		}
	}
	else {
		g->gameplay.replay.status = 1;
		AllocReplayBuffer(&g->gameplay.replay);
		AddReplayDataHeader(&g->config.play, &g->gameplay.replay, &g->audio, &g->gameplay);
	}
	if (g->gameplay.ghostBattle == 1) {
		if (g->sSelect.bmsList[g->sSelect.cur_song].keymode == 5) {
			LoadSceneG(g, &g->skstruct, SKINTYPE_5KEYSBATTLE);
			if (g->skinData.Data[g->skinData.skinID[13]].type != SKINTYPE_5KEYSBATTLE)
				ReadKeyConfig(g, fs::make_preferred("LR2files/Config/keyconfig.xml").data(),
					fs::make_preferred("LR2files/Config/openlr2-keyconfig.xml").data());
			else
				ReadKeyConfig(g, fs::make_preferred("LR2files/Config/keyconfig_5.xml").data(),
					fs::make_preferred("LR2files/Config/openlr2-keyconfig_5.xml").data());
		}
		else {
			LoadSceneG(g, &g->skstruct, SKINTYPE_7KEYSBATTLE);
			ReadKeyConfig(g, fs::make_preferred("LR2files/Config/keyconfig.xml").data(),
				fs::make_preferred("LR2files/Config/openlr2-keyconfig.xml").data());
		}
	}
	else if (g->config.select.control && (g->sSelect.metaSelected.keymode == 5 || g->sSelect.metaSelected.keymode == 7)) {
		if (g->config.play.battle == OPTION_BATTLE_OFF || g->config.play.battle == OPTION_BATTLE_DBATTLE) {
			LoadSceneG(g, &g->skstruct, SKINTYPE_9KEYS);
		}
		else if (g->config.play.battle == OPTION_BATTLE_BATTLE) {
			LoadSceneG(g, &g->skstruct, SKINTYPE_9KEYSBATTLE);
		}
		ReadKeyConfig(g, fs::make_preferred("LR2files/Config/keyconfig_p.xml").data(),
			fs::make_preferred("LR2files/Config/openlr2-keyconfig_p.xml").data());
	}
	else {
		switch (g->sSelect.metaSelected.keymode) {
		case 5:
			if (g->config.play.battle == OPTION_BATTLE_OFF) {
				LoadSceneG(g, &g->skstruct, SKINTYPE_5KEYS);
				if (g->skinData.Data[g->skinData.skinID[1]].type != SKINTYPE_5KEYS)
					ReadKeyConfig(g, fs::make_preferred("LR2files/Config/keyconfig.xml").data(),
						fs::make_preferred("LR2files/Config/openlr2-keyconfig.xml").data());
				else
					ReadKeyConfig(g, fs::make_preferred("LR2files/Config/keyconfig_5.xml").data(),
						fs::make_preferred("LR2files/Config/openlr2-keyconfig_5.xml").data());
			}
			else if (g->config.play.battle == OPTION_BATTLE_BATTLE) {
				LoadSceneG(g, &g->skstruct, SKINTYPE_5KEYSBATTLE);
				if (g->skinData.Data[g->skinData.skinID[13]].type != SKINTYPE_5KEYSBATTLE)
					ReadKeyConfig(g, fs::make_preferred("LR2files/Config/keyconfig.xml").data(),
						fs::make_preferred("LR2files/Config/openlr2-keyconfig.xml").data());
				else
					ReadKeyConfig(g, fs::make_preferred("LR2files/Config/keyconfig_5.xml").data(),
						fs::make_preferred("LR2files/Config/openlr2-keyconfig_5.xml").data());
			}
			else if (g->config.play.battle == OPTION_BATTLE_DBATTLE || g->config.play.battle == OPTION_BATTLE_SP2DP) {
				LoadSceneG(g, &g->skstruct, SKINTYPE_10KEYS);
				if (g->skinData.Data[g->skinData.skinID[3]].type != SKINTYPE_10KEYS)
					ReadKeyConfig(g, fs::make_preferred("LR2files/Config/keyconfig.xml").data(),
						fs::make_preferred("LR2files/Config/openlr2-keyconfig.xml").data());
				else
					ReadKeyConfig(g, fs::make_preferred("LR2files/Config/keyconfig_5.xml").data(),
						fs::make_preferred("LR2files/Config/openlr2-keyconfig_5.xml").data());
			}
			break;

		default:
			if (g->config.play.battle == OPTION_BATTLE_OFF) {
				LoadSceneG(g, &g->skstruct, SKINTYPE_7KEYS);
			}
			else if (g->config.play.battle == OPTION_BATTLE_BATTLE) {
				LoadSceneG(g, &g->skstruct, SKINTYPE_7KEYSBATTLE);
			}
			else if (g->config.play.battle == OPTION_BATTLE_DBATTLE || g->config.play.battle == OPTION_BATTLE_SP2DP) {
				LoadSceneG(g, &g->skstruct, SKINTYPE_14KEYS);
			}
			ReadKeyConfig(g, fs::make_preferred("LR2files/Config/keyconfig.xml").data(),
				fs::make_preferred("LR2files/Config/openlr2-keyconfig.xml").data());
			break;

		case 9:
			if (g->config.play.battle == OPTION_BATTLE_SP2DP) {
				LoadSceneG(g, &g->skstruct, SKINTYPE_7KEYS);
				ReadKeyConfig(g, fs::make_preferred("LR2files/Config/keyconfig.xml").data(),
					fs::make_preferred("LR2files/Config/openlr2-keyconfig.xml").data());
				break;
			}
			else if (g->config.play.battle == OPTION_BATTLE_OFF || g->config.play.battle == OPTION_BATTLE_DBATTLE) {
				LoadSceneG(g, &g->skstruct, SKINTYPE_9KEYS);
			}
			else if (g->config.play.battle == OPTION_BATTLE_BATTLE) {
				LoadSceneG(g, &g->skstruct, SKINTYPE_9KEYSBATTLE);
			}
			ReadKeyConfig(g, fs::make_preferred("LR2files/Config/keyconfig_p.xml").data(),
				fs::make_preferred("LR2files/Config/openlr2-keyconfig_p.xml").data());
			break;

		case 10:
			if (g->config.play.battle == OPTION_BATTLE_OFF) {
				LoadSceneG(g, &g->skstruct, SKINTYPE_10KEYS);
				if (g->skinData.Data[g->skinData.skinID[3]].type == SKINTYPE_10KEYS)
					ReadKeyConfig(g, fs::make_preferred("LR2files/Config/keyconfig_5.xml").data(),
						fs::make_preferred("LR2files/Config/openlr2-keyconfig_5.xml").data());
				else
					ReadKeyConfig(g, fs::make_preferred("LR2files/Config/keyconfig.xml").data(),
						fs::make_preferred("LR2files/Config/openlr2-keyconfig.xml").data());
			}
			else if (g->config.play.battle == OPTION_BATTLE_BATTLE || g->config.play.battle == OPTION_BATTLE_DBATTLE) {
				LoadSceneG(g, &g->skstruct, SKINTYPE_5KEYSBATTLE);
				if (g->skinData.Data[g->skinData.skinID[13]].type == SKINTYPE_5KEYSBATTLE)
					ReadKeyConfig(g, fs::make_preferred("LR2files/Config/keyconfig_5.xml").data(),
						fs::make_preferred("LR2files/Config/openlr2-keyconfig_5.xml").data());
				else
					ReadKeyConfig(g, fs::make_preferred("LR2files/Config/keyconfig.xml").data(),
						fs::make_preferred("LR2files/Config/openlr2-keyconfig.xml").data());
			}
			else if (g->config.play.battle == OPTION_BATTLE_SP2DP) {
				LoadSceneG(g, &g->skstruct, SKINTYPE_5KEYS);
				if (g->skinData.Data[g->skinData.skinID[1]].type == SKINTYPE_5KEYS)
					ReadKeyConfig(g, fs::make_preferred("LR2files/Config/keyconfig_5.xml").data(),
						fs::make_preferred("LR2files/Config/openlr2-keyconfig_5.xml").data());
				else
					ReadKeyConfig(g, fs::make_preferred("LR2files/Config/keyconfig.xml").data(),
						fs::make_preferred("LR2files/Config/openlr2-keyconfig.xml").data());
			}
			break;

		case 14:
			if (g->config.play.battle == OPTION_BATTLE_OFF || g->config.play.battle == OPTION_BATTLE_DBATTLE) {
				LoadSceneG(g, &g->skstruct, SKINTYPE_14KEYS);
			}
			else if (g->config.play.battle == OPTION_BATTLE_BATTLE) {
				LoadSceneG(g, &g->skstruct, SKINTYPE_7KEYSBATTLE);
			}
			else if (g->config.play.battle == OPTION_BATTLE_SP2DP) {
				LoadSceneG(g, &g->skstruct, SKINTYPE_7KEYS);
			}
			ReadKeyConfig(g, fs::make_preferred("LR2files/Config/keyconfig.xml").data(),
				fs::make_preferred("LR2files/Config/openlr2-keyconfig.xml").data());
			break;
		}
	}

	if (g->config.play.m_isLunaris) {
		LoadSceneG(g, &g->skstruct, SKINTYPE_7KEYS);
		ReadKeyConfig(g, fs::make_preferred("LR2files/Config/keyconfig.xml").data(),
			fs::make_preferred("LR2files/Config/openlr2-keyconfig.xml").data());
		g->gameplay.isAutoplay = 0;
	}
	for (int i = 0; i < g->skstruct.num_of_ImageFont; i++) {
		LoadFontForText(&g->skstruct.ImageFonts[i], &g->sSelect.bmsList[g->sSelect.cur_song].artist);
		LoadFontForText(&g->skstruct.ImageFonts[i], &g->sSelect.bmsList[g->sSelect.cur_song].genre);
		LoadFontForText(&g->skstruct.ImageFonts[i], &g->sSelect.bmsList[g->sSelect.cur_song].subartist);
		LoadFontForText(&g->skstruct.ImageFonts[i], &g->sSelect.bmsList[g->sSelect.cur_song].title);
		LoadFontForText(&g->skstruct.ImageFonts[i], &g->sSelect.bmsList[g->sSelect.cur_song].subtitle);
	}

	return 1;
}

int ProcS_Play(game *g, sqlite3* sql) {

	int iTemp;

	g->gameplay.hThreadPreview = {};
	g->gameplay.flag_closingPhase = 0;
	g->gameplay.p1Score.InitJudgeQueue();
	
	CSTR gData, gName;
	CSTR md5;
	if (g->gameplay.courseType == 0 || g->gameplay.courseType == 2) {
		md5 = g->sSelect.bmsList[g->sSelect.cur_song].courseHash[g->gameplay.courseStageNow];
	}
	else {
		md5 = g->sSelect.bmsList[g->sSelect.cur_song].hash;
	}

	if (g->net.rankingData.target_ID > 0) { // remove check isOnline. it will be processed integrally within GetTargetInfo along with the CustomIR.
		g->gameplay.targetScore.InitJudgeQueue();
		if ((g->gameplay.ghostBattle == 0 && g->gameplay.isAutoplay != 1) || g->gameplay.replay.status == 2) {
			g->net.GetTargetInfo(0, md5, &gData, &gName, &iTemp, &iTemp, &iTemp, &iTemp, &iTemp, &iTemp);
		}
		else {
			int origGauge = g->config.play.gaugeType[PLAYER_1];
			if(g->sSelect.bmsList[g->sSelect.cur_song].keymode > 9) {
				int iDpFlipTemp{};
				// TODO: make GetTargetInfo take a bool for dp flip
				g->net.GetTargetInfo(0, md5, &gData, &gName, &g->config.play.gaugeType[PLAYER_1], &g->config.play.random[PLAYER_1], &g->config.play.random[PLAYER_2], &iDpFlipTemp, &g->gameplay.randomseed, &iTemp);
				g->config.play.dpFlip = (iDpFlipTemp > 0);
			}
			else
				g->net.GetTargetInfo(0, md5, &gData, &gName, &g->config.play.gaugeType[PLAYER_1], &g->config.play.random[PLAYER_1], &g->config.play.random[PLAYER_2], &iTemp, &g->gameplay.randomseed, &iTemp);
			
			g->config.play.gaugeType[PLAYER_2] = g->config.play.gaugeType[PLAYER_1];
			g->config.play.random[PLAYER_2] = g->config.play.random[PLAYER_1];

			if (!g->gameplay.isAutoplay) {
				g->config.play.gaugeType[PLAYER_1] = origGauge;
			}
		}
		 // if g-battle is on, target_id is valid and replay is "recording", save the options to player 1
		if (g->gameplay.ghostBattle && g->gameplay.replay.status == 1) {
			OverwriteReplayData(&g->gameplay.replay, 0, 0x65, static_cast<short>(g->config.play.gaugeType[PLAYER_1]));
			OverwriteReplayData(&g->gameplay.replay, 0, 0x67, static_cast<short>(g->config.play.random[PLAYER_1]));
			OverwriteReplayData(&g->gameplay.replay, 0, 0xc9, static_cast<short>(OPTION_BATTLE_OFF));
		}
	}

	int scratchside;
	if (g->gameplay.flag_retry == 0) {
		InitGameplay(&g->gameplay, &g->config.play);
		scratchside = 0;
		if (g->sSelect.metaSelected.keymode == 10 && g->config.play.battle == OPTION_BATTLE_OFF && g->skinData.Data[g->skinData.skinID[3]].type == SKINTYPE_14KEYS) {
			scratchside = g->skstruct.scratchside_1 + g->skstruct.scratchside_2 * 2;
		}
		if (g->sSelect.metaSelected.keymode == 5 && (g->config.play.battle == OPTION_BATTLE_DBATTLE || g->config.play.battle == OPTION_BATTLE_SP2DP) && g->skinData.Data[g->skinData.skinID[3]].type == SKINTYPE_14KEYS) {
			scratchside = g->skstruct.scratchside_1 + g->skstruct.scratchside_2 * 2;
		}
		if (g->sSelect.metaSelected.keymode == 10 && g->config.play.battle == OPTION_BATTLE_OFF && g->skinData.Data[g->skinData.skinID[13]].type == SKINTYPE_7KEYSBATTLE) {
			scratchside = g->skstruct.scratchside_1 + g->skstruct.scratchside_2 * 2;
		}
		if (g->sSelect.metaSelected.keymode == 5 && g->config.play.battle == OPTION_BATTLE_BATTLE && g->skinData.Data[g->skinData.skinID[13]].type == SKINTYPE_7KEYSBATTLE) {
			scratchside = g->skstruct.scratchside_1 + g->skstruct.scratchside_2 * 2;
		}
		if (g->sSelect.metaSelected.keymode == 5 && g->config.play.battle == OPTION_BATTLE_OFF && g->skinData.Data[g->skinData.skinID[1]].type == SKINTYPE_7KEYS) {
			scratchside = g->skstruct.scratchside_1 + g->skstruct.scratchside_2 * 2;
		}

		int tmpBattle = g->config.play.battle;
		if (g->gameplay.ghostBattle) g->config.play.battle = OPTION_BATTLE_BATTLE;
		if (g->rec.recMode == 4) {
			ErrorLogFmtAdd("bms2aviの準備\n");
			g->config.system.isablebmsthread = 1;
			g->config.play.bga = 1;
			g->config.system.vsync = 1;
			g->cmd_nosave = 1;
			g->is_recordmode = 1;
			g->cmd_auto = 1;
			g->gameplay.isPreviewLoad = 0;
			g->audio.cmd_mediaOut = true;
			g->cmd_directplay = 1;
			g->directoryPath = g->sSelect.metaSelected.filepath;
			g->is_recordmode = 1;
			if (g->directoryPath.length() == 0) {
				cstrSprintf(&g->directoryPath, "%smovie.avi", g->baseDirectory.body);
			}
			g->rec.recMode = 2;
			if (g->gameplay.replay.status == 2) {
				g->audio.replay2avi = true;
			}
			else {
				g->rec.recMode = 1;
				g->gameplay.isAutoplay = 1;
			}
			g->audio.cmd_mediaOut = true;
		}

		ParseBmsFile(&g->gameplay, g->sSelect.metaSelected.filepath, &g->audio, &g->config, &g->sSelect.metaSelected, g->skstruct.flag_BGA, scratchside);
		g->config.play.battle = tmpBattle;
	}
	else {
		InitGameplay_retry(&g->gameplay, &g->audio, g);
	}
	
	if (g->config.play.m_isLunaris) {
		LUNARIS_START(g);
	}
	
	if (g->is_recordmode && g->rec.writeSamplePos <= 0) {
		g->rec.PrepareAVIRecord(g->config.tools.movie_framerate, 24, g->directoryFilename, (g->skstruct.fadeout + g->gameplay.song_runtime + g->skstruct.loadstart + g->skstruct.loadend + g->skstruct.playstart + 500.0) * g->config.tools.movie_framerate / 1000.0, GetMainWindowHandle());
		g->timer1.flagMovieTimer = true;
		g->timer1.movieFramerate = g->config.tools.movie_framerate;
		g->timer1.movieTimer = 0.0;
		if (g->is_recordmode) SetManualTimerFlag(&g->timer1, 1);
		InitTimer(&g->timer1);
		g->gameplay.timetick = GetTimeWrap();
		if (g->gameplay.flag_longsound || g->gameplay.flag_0note) {
			MessageBoxA(NULL, "規約違反のbmsの可能性があるので、この機能は利用できません。", "エラー", 0);
			g->procSelecter = 0;
			g->is_recordmode = 0;
			return 0;
		}
		if (g->rec.recMode == 2) {
			g->audio.aviTimer = 0.0;
			GetSoundBuffer(&g->audio, g->skstruct.loadstart + g->gameplay.song_runtime + g->skstruct.loadend + g->skstruct.playstart + 60000.0, g->config.tools.mp3_volume);
		}
	}

	g->gameplay.highScore.InitJudgeQueue();
	if (g->gameplay.isGhostDisabled == 0) {
		const SONGDATA& songData = g->sSelect.bmsList[g->sSelect.cur_song];

		bool useIRGhost = songData.myIRbest.has_value() && songData.myIRbest.value().stat_exscore > songData.mybest.stat_exscore;
		ReadGhostToScore(sql, md5, &g->gameplay.highScore, useIRGhost);
	}

	if (g->net.rankingData.target_ID > 0) {
		if (gData.length() <= 0 || gData.isDiff("Z") == 0) {
			ErrorLogFmtAdd("ゴースト無しでターゲットを設定します ターゲット番号 %d ターゲット名 %s\n", g->net.rankingData.target_number, g->net.rankingData.ranking[g->net.rankingData.target_number].name.body);

			g->gameplay.targetScore.judgeExpect[5] = g->net.rankingData.ranking[g->net.rankingData.target_number].pg;
			g->gameplay.targetScore.judgeExpect[4] = g->net.rankingData.ranking[g->net.rankingData.target_number].gr;
			g->gameplay.targetScore.judgeExpect[3] = g->net.rankingData.ranking[g->net.rankingData.target_number].gd;
			g->gameplay.targetScore.judgeExpect[2] = g->net.rankingData.ranking[g->net.rankingData.target_number].bd;
			g->gameplay.targetScore.judgeExpect[1] = g->net.rankingData.ranking[g->net.rankingData.target_number].pr;
			g->gameplay.targetScore.totalnotes = g->gameplay.player[PLAYER_1].totalnotes;
			g->gameplay.targetScore.name = g->net.rankingData.ranking[g->net.rankingData.target_number].name;
			g->gameplay.targetScore.exscore = g->net.rankingData.ranking[g->net.rankingData.target_number].gr + g->net.rankingData.ranking[g->net.rankingData.target_number].pg * 2;
			g->gameplay.targetType = 2;
		}
		else {
			g->gameplay.targetScore.DecodeGhostData(gData);
			g->gameplay.targetScore.name = gName;
			g->gameplay.targetType = 2;
		}
	}
	else{
		g->gameplay.targetScore.InitJudgeQueue();
		switch (g->config.play.p1_target) {
			case 0:
				g->gameplay.targetScore.SetDefaultGhost(g->config.play.target_percent, g->gameplay.player[PLAYER_1].totalnotes);
				g->gameplay.targetType = 0;
				break;

			case 1:
				if (g->gameplay.isGhostDisabled == 0) {
					if (g->gameplay.highScore.exscore <= 0) {
						g->gameplay.targetScore.SetDefaultGhost(g->config.play.target_percent, g->gameplay.player[PLAYER_1].totalnotes);
						g->gameplay.targetType = 2;
					}
					else {
						g->gameplay.targetScore.SetDefaultGhost(g->config.play.target_percent, g->gameplay.player[PLAYER_1].totalnotes);
						g->gameplay.targetType = 1;
					}
					break;
				}
			case 5:
				g->gameplay.targetScore.SetDefaultGhost(g->config.play.target_percent, g->gameplay.player[PLAYER_1].totalnotes);
				g->gameplay.targetType = 2;
				break;

			case 2:
				g->gameplay.targetScore.SetDefaultGhost(88, g->gameplay.player[PLAYER_1].totalnotes);
				g->gameplay.targetType = 2;
				break;
			case 3:
				g->gameplay.targetScore.SetDefaultGhost(77, g->gameplay.player[PLAYER_1].totalnotes);
				g->gameplay.targetType = 2;
				break;
			case 4:
				g->gameplay.targetScore.SetDefaultGhost(66, g->gameplay.player[PLAYER_1].totalnotes);
				g->gameplay.targetType = 2;
				break;
			case 6:
			case 7:
				if (g->gameplay.isGhostDisabled == 0) {
					iTemp = 0;
					g->net.GetTargetInfo(g->config.play.p1_target, md5, &gData, &gName, &iTemp, &iTemp, &iTemp, &iTemp, &iTemp, &iTemp);
					if (gData.length() > 0 && g->config.play.p1_target != 8) {
						g->gameplay.targetScore.DecodeGhostData(gData);
						g->gameplay.targetScore.name = gName;
						g->gameplay.targetType = 2;
					}
					if (g->gameplay.targetScore.exscore == 0) {
						g->gameplay.targetScore.SetDefaultGhost(g->config.play.target_percent, g->gameplay.player[PLAYER_1].totalnotes);
						g->gameplay.targetType = 2;
					}
					break;
				}
				else {
					g->gameplay.targetScore.SetDefaultGhost(g->config.play.target_percent, g->gameplay.player[PLAYER_1].totalnotes);
					g->gameplay.targetType = 2;
				}
				break;
			case 8:
				if (g->gameplay.isGhostDisabled == 0) {
					iTemp = 0;
					int exscore = 0;
					g->net.GetTargetInfo(g->config.play.p1_target, md5, &gData, &gName, &iTemp, &iTemp, &iTemp, &iTemp, &iTemp, &exscore);
					
					if (exscore == 0) {
						g->gameplay.targetScore.SetDefaultGhost(g->config.play.target_percent, g->gameplay.player[PLAYER_1].totalnotes);
						g->gameplay.targetType = 2;
						break;
					}
					g->gameplay.targetScore.SetGhost(exscore, g->gameplay.player[PLAYER_1].totalnotes, "AVERAGE");
				}
				else {
					g->gameplay.targetScore.SetDefaultGhost(g->config.play.target_percent, g->gameplay.player[PLAYER_1].totalnotes);
					g->gameplay.targetType = 2;
				}
				break;
		}
	}

	for(size_t i = 0; i < 2; ++i) {
		g->gameplay.player[i].hiterror.ema = {};
		g->gameplay.player[i].hiterror.notes.reset(g->skstruct.src_HITERROR[i].op1);
	}
	g->gameplay.player[PLAYER_1].hiterror.ema_dp_p1 = {};
	g->gameplay.player[PLAYER_1].hiterror.notes_dp_p1.reset(g->skstruct.src_HITERROR[2].op1);
	g->gameplay.player[PLAYER_1].hiterror.ema_dp_p2 = {};
	g->gameplay.player[PLAYER_1].hiterror.notes_dp_p2.reset(g->skstruct.src_HITERROR[3].op1);

	SetObjectString(1, g->gameplay.targetScore.name, g->txtStruct.objectStr);
	std::jthread(ProcGameThread, g).detach(); // removed SetThreadPriority(hG, -1);
	return 1;
}

int ProcE_Play(game* g, sqlite3* sql) {
	CSTR skinMD5;
	cstrSprintf(&skinMD5, fs::make_preferred("LR2files/SkinCustomize/%s.xml").data(), g->skstruct.skinMD5.body);
	SkinUser tmpSk;
	ReadSkinCustomize(&tmpSk, skinMD5);
	tmpSk.adjust.shift_x = g->skstruct.adjust.shift_x;
	tmpSk.adjust.size_y = g->skstruct.adjust.size_y;
	tmpSk.adjust.shift_y = g->skstruct.adjust.shift_y;
	tmpSk.adjust.size_x = g->skstruct.adjust.size_x;
	tmpSk.adjust.judge_x = g->skstruct.adjust.judge_x;
	tmpSk.adjust.rate_x = g->skstruct.adjust.rate_x;
	tmpSk.adjust.rate_y = g->skstruct.adjust.rate_y;
	tmpSk.adjust.note_x[PLAYER_1] = g->skstruct.adjust.note_x[PLAYER_1];
	tmpSk.adjust.judge_y = g->skstruct.adjust.judge_y;
	tmpSk.adjust.dark_type = g->skstruct.adjust.dark_type;
	tmpSk.adjust.note_y[PLAYER_2] = g->skstruct.adjust.note_y[PLAYER_2];
	tmpSk.adjust.note_y[PLAYER_1] = g->skstruct.adjust.note_y[PLAYER_1];
	tmpSk.adjust.note_x[PLAYER_2] = g->skstruct.adjust.note_x[PLAYER_2];
	WriteSkinCustomizeXml(&tmpSk, skinMD5);
	SetTarget(g);

	if (g->gameplay.isAutoplay) {
		g->procSelecter = SCENE_SELECT;
		if (g->is_recordmode == 0) {
			for (int i = 0; i < SLOTS; i++) {
				StopSound(&g->audio, &g->gameplay.keysound[i]);
				ReleaseSound(&g->audio, &g->gameplay.keysound[i]);
			}
			ErrorLogAdd("BMSの音を初期化しました\n");
		}
	}
	else if (g->gameplay.player[PLAYER_1].note_current == 0 && g->gameplay.player[PLAYER_2].note_current == 0 && !g->config.play.m_isLunaris) {
		g->procSelecter = SCENE_SELECT;
		for (int i = 0; i < SLOTS; i++) {
			StopSound(&g->audio, &g->gameplay.keysound[i]);
			ReleaseSound(&g->audio, &g->gameplay.keysound[i]);
		}
		ErrorLogAdd("BMSの音を初期化しました\n");
	}
	else if (g->gameplay.player[PLAYER_1].judgecount[3] + g->gameplay.player[PLAYER_1].judgecount[4] + g->gameplay.player[PLAYER_1].judgecount[5] != 0) {
		SaveResult(g, sql);
	}
	else if (!g->config.play.m_isLunaris && g->config.play.battle != OPTION_BATTLE_BATTLE) {
		g->procSelecter = SCENE_SELECT;
		for (int i = 0; i < SLOTS; i++) {
			StopSound(&g->audio, &g->gameplay.keysound[i]);
			ReleaseSound(&g->audio, &g->gameplay.keysound[i]);
		}
		ErrorLogAdd("BMSの音を初期化しました\n");
	}
	else if ((g->gameplay.player[PLAYER_2].judgecount[3] + g->gameplay.player[PLAYER_2].judgecount[4] + g->gameplay.player[PLAYER_2].judgecount[5] != 0) || g->config.play.battle != OPTION_BATTLE_BATTLE) {
		SaveResult(g, sql);
	}
	else {
		g->procSelecter = SCENE_SELECT;
		for (int i = 0; i < SLOTS; i++) {
			StopSound(&g->audio, &g->gameplay.keysound[i]);
			ReleaseSound(&g->audio, &g->gameplay.keysound[i]);
		}
		ErrorLogAdd("BMSの音を初期化しました\n");
	}

	ReadKeyConfig(g, fs::make_preferred("LR2files/Config/keyconfig.xml").data(),
		fs::make_preferred("LR2files/Config/openlr2-keyconfig.xml").data());
	if (g->net.rankingData.target_ID != 0) {
		if (auto& backup = g->gameplay.playConfigBackupBeforeTargetSomething)
		{
			g->config.play = *backup;
			backup.reset();
		}
		else {
			ErrorLogAdd("BUG: playConfigBackupBeforeTargetSomething is not filled but was supposed to\n");
		}
	}
	if (g->gameplay.replay.status == 2) {
		if (auto& backup = g->gameplay.replay.playConfigBackupBeforeWatchingReplay) {
			g->config.play = *backup;
			backup.reset();
		}
		else {
			ErrorLogAdd("BUG: playConfigBackupBeforeWatchingReplay is not filled but was supposed to\n");
		}
		ReleaseReplayBuffer(&g->gameplay.replay);
		if (auto& backup = g->gameplay.replay.audioParamBackupBeforeWatchingReplay)
		{
			g->audio.param.eq_gain[0] = backup->eq_gain[0];
			g->audio.param.eq_gain[1] = backup->eq_gain[1];
			g->audio.param.eq_gain[3] = backup->eq_gain[3];
			g->audio.param.eq_gain[4] = backup->eq_gain[4];
			g->audio.param.eq_gain[2] = backup->eq_gain[2];
			g->audio.param.eq_gain[6] = backup->eq_gain[6];
			g->audio.param.eq_on = backup->eq_on;
			g->audio.param.eq_gain[5] = backup->eq_gain[5];
			for (int i = 0; i < 3; i++) {
				g->audio.param.fxParam[i][PLAYER_1] = backup->fxParam[i][PLAYER_1];
				g->audio.param.fxParam[i][PLAYER_2] = backup->fxParam[i][PLAYER_2];
				g->audio.param.fxChannel[i] = backup->fxChannel[i];
				g->audio.param.fxType[i] = backup->fxType[i];
				g->audio.param.fx_on[i] = backup->fx_on[i];
			}
			g->audio.param.pitch_on = backup->pitch_on;
			g->audio.param.pitch_type = backup->pitch_type;
			g->audio.param.volume_BGM = backup->volume_BGM;
			g->audio.param.pitch_amount = backup->pitch_amount;
			g->audio.param.volume_key = backup->volume_key;
			g->audio.param.fx_volume_on = backup->fx_volume_on;
			g->audio.param.volume_master = backup->volume_master;
			backup.reset();
		}
		else {
			ErrorLogAdd("BUG: audioParamBackupBeforeWatchingReplay is not filled but was supposed to\n");
		}
		ApplySoundFX(&g->audio, 1, g->config.sound.disableDSP);
	}
	else if (g->gameplay.replay.status == 1) {
		if (g->gameplay.isAutoplay == 0) {
			if (g->sSelect.bmsList[g->sSelect.cur_song].courseType == 2 || g->sSelect.bmsList[g->sSelect.cur_song].courseType == 0) {
				CSTR tmp;
				cstrSprintf(&tmp, "__%d", g->gameplay.courseStageNow);
				OverwriteReplayData(&g->gameplay.replay, 0, 0x65, static_cast<short>(g->gameplay.player[PLAYER_1].clearGaugeTypeCourse));
				OverwriteReplayData(&g->gameplay.replay, 0, 0x97, static_cast<short>(g->gameplay.player[PLAYER_2].clearGaugeTypeCourse));
				SaveReplay(&g->gameplay.replay, tmp, g->config.player.id);
			}
			else if (g->config.play.replay == 1) {
				OverwriteReplayData(&g->gameplay.replay, 0, 0x65, static_cast<short>(g->gameplay.player[PLAYER_1].gaugeType));
				OverwriteReplayData(&g->gameplay.replay, 0, 0x97, static_cast<short>(g->gameplay.player[PLAYER_2].gaugeType));
				if (SaveReplay(&g->gameplay.replay, g->sSelect.bmsList[g->sSelect.cur_song].hash, g->config.player.id) == 1)
					g->sSelect.bmsList[g->sSelect.cur_song].replayExist = 1;
			}
			else if (g->config.play.replay == 2) {
				if (g->sSelect.bmsList[g->sSelect.cur_song].mybest.stat_exscore <= g->gameplay.player[PLAYER_1].exscore && g->gameplay.player[PLAYER_1].exscore > 0) {
					OverwriteReplayData(&g->gameplay.replay, 0, 0x65, static_cast<short>(g->gameplay.player[PLAYER_1].gaugeType));
					OverwriteReplayData(&g->gameplay.replay, 0, 0x97, static_cast<short>(g->gameplay.player[PLAYER_2].gaugeType));
					if (SaveReplay(&g->gameplay.replay, g->sSelect.bmsList[g->sSelect.cur_song].hash, g->config.player.id) == 1)
						g->sSelect.bmsList[g->sSelect.cur_song].replayExist = 1;
				}
			}
			else if (g->config.play.replay == 3) {
				if (g->gameplay.player[PLAYER_1].clearType >= 2 && g->gameplay.player[PLAYER_1].exscore > 0) {
					OverwriteReplayData(&g->gameplay.replay, 0, 0x65, static_cast<short>(g->gameplay.player[PLAYER_1].gaugeType));
					OverwriteReplayData(&g->gameplay.replay, 0, 0x97, static_cast<short>(g->gameplay.player[PLAYER_2].gaugeType));
					if (SaveReplay(&g->gameplay.replay, g->sSelect.bmsList[g->sSelect.cur_song].hash, g->config.player.id) == 1)
						g->sSelect.bmsList[g->sSelect.cur_song].replayExist = 1;
				}
			}
			else if (g->config.play.replay == 4) {
				if (g->gameplay.player[PLAYER_1].clearType == 5 && g->gameplay.player[PLAYER_1].exscore > 0) {
					OverwriteReplayData(&g->gameplay.replay, 0, 0x65, static_cast<short>(g->gameplay.player[PLAYER_1].gaugeType));
					OverwriteReplayData(&g->gameplay.replay, 0, 0x97, static_cast<short>(g->gameplay.player[PLAYER_2].gaugeType));
					if (SaveReplay(&g->gameplay.replay, g->sSelect.bmsList[g->sSelect.cur_song].hash, g->config.player.id) == 1)
						g->sSelect.bmsList[g->sSelect.cur_song].replayExist = 1;
				}
			}
		}
		ReleaseReplayBuffer(&g->gameplay.replay);
	}

	if (g->gameplay.isAutoplay == 1 && (g->gameplay.courseType == 0 || g->gameplay.courseType == 2) && g->gameplay.courseStageNow < g->gameplay.courseStageCount - 1 && g->gameplay.flag_closingPhase == 0) {
		g->gameplay.courseStageNow++;
		g->procSelecter = SCENE_PLAY;
	}

	return 1;
}
