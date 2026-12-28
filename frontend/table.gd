extends "res://display.gd"

# 逻辑坐标 640 × 432，画面放大两倍。每格的边长与原版相同。
const CELL := 46
const GEM_SCORE_SIZE := 54
const START := Vector2(42,32)
const BOARD := Rect2(42,32,368,368)
const BOARD_OFFSET := Vector2(188,0)
const PANEL_OFFSET := Vector2(-404,0)
const GemArt := preload("res://fx/special_gems.gd")
const STAGE_NAMES := ["初燃之火","纵横风暴","爆破狂欢","虹彩狂潮","完美终章"]
const STAGE_ICONS := [0,10,19,29,24]
enum Stage { PLAYING, CLEARED, FAILED }
var stage := 1
var stage_count := 5
var goal := 0
var state := Stage.PLAYING
var has_next := false
var fever_chain := 5
var gem_values := PackedInt32Array()
var level_start := PackedStringArray()
var created := []
var triggered := []
var bonus := 0
var fever := false
var group_size := 1
var rule_page := 0
const PICK_LEVEL := 9
const FIRST_LEVEL_ROW := 10
const LEVEL_HEADER := Rect2(443,39,158,22)
var level_options := []
var picked_level := 1
var return_modal := ""
const BUTTONS := [
	Rect2(443,254,54,55),Rect2(443,320,54,55),
	Rect2(504,342,46,34),Rect2(555,342,46,34),
	Rect2(266,305,108,30),Rect2(443,394,51,25),Rect2(496,394,54,25),Rect2(555,395,46,22),
	Rect2(177,305,136,30)
]
const CONFIRM := BUTTONS[4]
const KEY_DEPTH := [5,5,4,4,5,0,0,3,5]
const RATE_COLORS := [Color("236589"),Color("ae580f"),Color("c23632")]
const RATE_LABELS := ["1X","1.5X","2X"]
const NAMES := ["ruby","amber","moonstone","emerald","sapphire","amethyst"]
const COLORS := ["fd7168","ff9f45","bcdcf5","5bdd9b","73cdfc","d696ff"]
const ScoreFire := preload("res://fx/score_fire.gd")
const BASE_BOX := Color("078ae7")
const CHAIN_BOX := Color("ec413b")
var blue_fire := ScoreFire.new(BASE_BOX,Color("5efaff"),73,-1.0)
var red_fire := ScoreFire.new(CHAIN_BOX,Color("ff964e"),127,1.0)
var sfx := preload("res://fx/game_audio.gd").new()
var cue_index := -1

var game_seed := 43
var history := PackedStringArray()
var board := PackedInt32Array()
var score := 0
var steps := 0
var max_chain := 0
var suggestion := []
var next_board := PackedInt32Array()
var result_waiting := false
var results := []
var selected := -1
var hinting := false
const AUTO_GAP := .46
var auto_on := false
var auto_wait := 0.0
var hover := -1
var pressed := -1
var origin := Vector2.ZERO
var drag_from := -1
var drag_to := -1
var drag_delta := Vector2.ZERO
const DRAG_START := 3.0
const DRAG_COMMIT := CELL*.28
const GRIP_LIFT := Vector2(0,-2)
const GRIP_SCALE := 1.055
const GRIP_TILT := .028
const DRAG_SLIDE := .172
const DRAG_GLINT := .086
const DRAG_WAIT := .018
# 目标格由输入决定，绘制进度单独保存。鼠标甩得再快也会画出错身的过程。
var drag_aim := -1      # 鼠标当前指向的邻格
# 左右上下分别记录让位的程度和速度。转弯时，原来的邻格可以和下一格同时移动。
const LANES := [-1,1,-8,8]
var drag_goal := Vector4.ZERO
var drag_weights := Vector4.ZERO
var drag_velocity := Vector4.ZERO
var drag_progress := 0.0
var last_button := -1
var modal := ""
var best_clear := 0
var win_age := 0.0
const WIN_KEY := Rect2(214,294,212,36)
var problem := ""

# 动画只负责表现一次交换。phase 为空时才可以走下一步。
var phase := ""
var active := false
var playback: Tween
var progress := 0.0
var first := -1
var second := -1
var cleared := []
const FallPlan := preload("res://fx/fall_plan.gd")
var fall := FallPlan.new()
var before_clear := PackedInt32Array()
var chain := 0
var fire_level := 0.0
var fire_drift := 0.0
var fire_decay := 0.0
var points := 0
var star: Texture2D
# 棋盘大字的四行字面分别为香槟金、青玉、烟紫和玫瑰铜。
var perfect_ink: Texture2D
var ink_row := 1 # 青玉。配色试玩入口仍能指定其余三款。
var blast := preload("res://fx/detonation.gd").new()
var black_hole := preload("res://fx/black_hole.gd").new()
const GoldEclipse := preload("res://fx/gold_eclipse.gd")
var gold_eclipse := GoldEclipse.new()
var field := preload("res://fx/warp_field.gd").new()
var full_clear := false
var cursor_cell := -1
var hover_head := -1
var hover_tail := -1
var focus_age := 0.0
var lifts: Array[GemLift] = []
var from_selection := false
var will_match := false
const SWAP_TIME := .36
const RETURN_TIME := .25
var took_record := false
var tally := PackedInt32Array()
var beat := 0.0
var cadence := 1.0
# 落子时间和分数转入的时间分开，计分结束后还可以继续落子。
var settle_time := 0.0
var transfer_time := 0.0
var roll_lead := 0.0
var duration := 0.0
# 普通三消每拍报一颗。最后一颗起跳后留三拍，前一拍跳完，后两拍读乘式。
const POINT_INTERVAL := .25
const LABEL_LIFE := POINT_INTERVAL+.035
const FORMULA_HOLD := 3.0*POINT_INTERVAL
const TOTAL_TAIL := .08
const AWARD_TIME := 0.16
const CLEAR_TIME := FallPlan.FIRST_GONE
const SPEND_TIME := .55
var spend_age := -1.0
var idle_time := 0.0
var idle_strength := 0.0
var idle_layer := Node2D.new()
var idle_draws: Array[Callable] = []
var float_numbers := false

# 一颗宝石一份状态。鼠标折返时只改变目标高度，保留当前高度和速度。
class GemLift:
	var height := 0.0
	var speed := 0.0

	# 只有鼠标此刻所在的格子继续抬起。上一格保留余势，离开两格后更快收尾。
	func update(under_mouse: bool, nearby: bool, delta: float) -> bool:
		var target := 1.0 if under_mouse else 0.0
		if height==target and speed==0.0: return false
		var rate := 50.0 if under_mouse else (39.0 if nearby else 96.0)
		_move(target,rate,delta)
		return true

	# 保留折返瞬间的速度，用临界阻尼平滑过渡到目标高度。
	func _move(target: float, rate: float, dt: float) -> void:
		var gap := height-target
		var v := speed+rate*gap
		var decay := exp(-rate*dt)
		height = target+(gap+v*dt)*decay
		speed = (speed-rate*v*dt)*decay
		if absf(height-target)<.002 and absf(speed)<.1:
			height = target
			speed = 0.0

func texture_file(key: String) -> Texture2D:
	var file := "res://art/" + key + ".png"
	if FileAccess.file_exists(file + ".import") and ResourceLoader.exists(file):
		return load(file)
	return ImageTexture.create_from_image(Image.load_from_file(file))

# 按截图中的窗口宽度打开。给标题栏和边框留出空间，小屏幕等比缩小。
func _window_size(usable: Vector2i) -> Vector2i:
	var width := minf(1496.0,usable.x-32.0)
	var ratio := minf(width/SIZE.x,(usable.y-64.0)/SIZE.y)
	return Vector2i((SIZE*ratio).round())

func _ready() -> void:
	_setup_display()
	field.attach(self)
	# 待机数字和胜利标题共用平滑插值，棋盘仍用原来的像素采样。
	idle_layer.texture_filter = CanvasItem.TEXTURE_FILTER_LINEAR
	idle_layer.draw.connect(_draw_idle)
	add_child(idle_layer)
	for i in 64:
		lifts.append(GemLift.new())
	for key in NAMES:
		gems.append(texture_file(key))
	# 一次性生成四套叠饰，共用原有选中、拖动、翻转和下落动画。
	for kind in range(1,5):
		for key in NAMES:
			var original := Image.load_from_file("res://art/"+key+".png")
			var decorated := GemArt.decorate(original,kind,key)
			gems.append(ImageTexture.create_from_image(decorated))
	star = texture_file("kenney/star_07")
	perfect_ink = texture_file("perfect_ink")
	for i in 4:
		if ("--ink-"+str(i+1)) in OS.get_cmdline_user_args(): ink_row = i
	blast.flame = texture_file("blast")
	blast.ring = texture_file("ring")
	var window := get_window()
	var space := DisplayServer.screen_get_usable_rect(window.current_screen)
	if space.size.y > 400 and space.size.x > 400 and window.mode == Window.MODE_WINDOWED:
		window.size = _window_size(space.size)
		if not OS.get_cmdline_args().has("--position"):
			window.move_to_center()
	window.mouse_exited.connect(_leave_board)
	window.focus_exited.connect(_leave_board)
	sfx.prepare(self)
	if "--black-hole-demo" in OS.get_cmdline_user_args():
		_start(52, _level_route(2))
		if board.size()!=64: return
		for move_ in [Vector2i(18,19), Vector2i(45,44)]:
			if modal!="" or auto_on or _ended(): break
			active = true
			await _animate("",.63)
			_select(move_.x)
			await _animate("",.44)
			await _swap(move_.x,move_.y)
		if DisplayServer.get_name()=="headless": print("Black hole demo ",stage," ",score," ",steps," ",active)
		return
	if "--arrows-demo" in OS.get_cmdline_user_args():
		_start(39, _level_route(2))
		if DisplayServer.get_name()=="headless" and board.size()==64:
			print("Arrow demo ",stage," ",board[18]," ",board[45]," ",steps)
		return
	if "--perfect-demo" in OS.get_cmdline_user_args():
		_start(18, _level_route(4))
		if board.size()!=64: return
		active = true
		await _animate("",.62)
		_select(27)
		await _animate("",.44)
		await _swap(27,28)
		if DisplayServer.get_name()=="headless": print("Perfect demo score ",score," ink ",ink_row+1)
		return
	if "--blast-demo" in OS.get_cmdline_user_args():
		# 实际对局的上一手合成炸弹，从下一步起演示引爆，结束后可以接着玩。
		_start(3635,PackedStringArray(["11","12"]))
		if board.size()!=64: return
		level_start.clear()
		var previous := _query(history)
		if previous.is_empty(): return
		for wave in previous.rounds:
			best_clear = maxi(best_clear,wave.clear.size())
			max_chain = maxi(max_chain,int(wave.chain))
		active = true
		await _animate("",.66)
		_select(19)
		await _animate("",.51)
		await _swap(19,27)
		if DisplayServer.get_name()=="headless": print("Blast demo score ",score)
		return
	var demo := "--demo" in OS.get_cmdline_user_args()
	# 固定演示用后端提示自然触发五轮消除。
	_start(465 if demo else randi_range(1,999999))
	if demo and _valid_hint():
		active = true
		hinting = true
		queue_redraw()
		await _animate("",.95)
		_select(int(suggestion[0]))
		await _animate("",.82)
		await _swap(int(suggestion[0]),int(suggestion[1]))

func _process(delta: float) -> void:
	# 交换与结算共用玩家选定的倍速。鼠标跟手、悬停和待机按真实时间响应。
	var game_delta := delta*_play_rate()
	if auto_on: _auto_step(game_delta)
	var moving := false
	if modal=="挑战成功":
		win_age += delta
		moving = true
	if drag_from>=0 and not active:
		_follow_drag(delta)
	# 连锁跨过计分、消除和落子。每次只向上升一档，保留火舌的运动轨迹。
	if chain >= 2 or fire_level > 0.0:
		var target := clampi(chain-1,0,3)
		var speed := 1.0/.20 if target > 0 else fire_decay
		fire_level = move_toward(fire_level,target,game_delta*speed)
		fire_drift += game_delta*(2.15+.38*fire_level)
		moving = true
	if spend_age >= 0.0:
		spend_age += game_delta
		if spend_age >= SPEND_TIME: spend_age = -1.0
		moving = true
	# 总分始终沿用当前时钟。其余读数在交换时收回待机偏移，让出计分动作。
	if not modal or active: idle_time += delta
	if not modal:
		var waiting := phase.is_empty()
		idle_strength = move_toward(idle_strength,1.0 if waiting else 0.0,delta*(3.5 if waiting else 8.0))
		if idle_layer.visible: idle_layer.queue_redraw()
	else:
		idle_strength = 0.0
	if selected >= 0 and not modal:
		focus_age += delta
		moving = true
	if _update_hover(delta):
		moving = true
	if moving:
		queue_redraw()

# 达标时可能还有剩余步数，能否走棋以本关状态为准。
func _ended() -> bool:
	return state != Stage.PLAYING

# 自动和手动共用一次交换的完整流程。每步只取当前棋盘的合法提示。
func _auto_step(delta: float) -> void:
	if active or modal or pressed>=0 or last_button>=0: return
	if _ended() or not _valid_hint():
		auto_on = false
		queue_redraw()
		return
	auto_wait -= delta
	if auto_wait>0.0: return
	auto_wait = AUTO_GAP
	_swap(int(suggestion[0]),int(suggestion[1]))

func _valid_hint() -> bool:
	if suggestion.size()!=2: return false
	return _neighbors(int(suggestion[0]),int(suggestion[1]))

# 一帧里可能收到几十次移动事件。绘制时只取最后的落点，不补触发中途跨过的格子。
func _update_hover(delta: float) -> bool:
	var moving := false
	var focus := cursor_cell if not (active or modal or hinting or pressed>=0) else -1
	if focus!=hover_head:
		hover_tail = hover_head
		hover_head = focus
	for i in lifts.size():
		var lift := lifts[i]
		if i!=focus and lift.height==0.0 and lift.speed==0.0: continue
		var nearby := i==hover_tail and (focus<0 or _center(i).distance_squared_to(_center(focus))<=2.0*CELL*CELL)
		if lift.update(i==focus and i!=selected,nearby,delta):
			moving = true
	return moving

func _leave_board() -> void:
	cursor_cell = -1
	hover = -1
	_cancel_pointer()
	queue_redraw()

# 只传种子、有效交换和过关标记。重试从本关入口重放，不丢掉前面通关的记录。
func _query(moves: PackedStringArray) -> Dictionary:
	var args := PackedStringArray([str(game_seed)])
	args.append_array(moves)
	var output := []
	var exec_path := ProjectSettings.globalize_path("res://bin/campaign.exe")
	var status := OS.execute(exec_path, args, output, false, false)
	if status == 0 and not output.is_empty():
		var reply = JSON.parse_string(output[0])
		if reply is Dictionary and reply.get("protocol") == 2 and reply.board.size() == 64 and reply.get("level_options",[]).size()==STAGE_NAMES.size():
			reply.board = PackedInt32Array(reply.board)
			for wave in reply.rounds:
				wave.after = PackedInt32Array(wave.after)
			return reply
	problem = "未能运行 bin/campaign.exe"
	modal = "后端连接失败"
	push_error(problem + " (%d)" % status)
	queue_redraw()
	return {}

func _level_route(number: int) -> PackedStringArray:
	return PackedStringArray(["level",str(number)])

func _advance() -> void:
	if state != Stage.CLEARED: return
	if has_next:
		var moves := history.duplicate()
		moves.append("next")
		_start(game_seed,moves)
	else:
		_start(randi_range(1,999999))

func _start(new_seed: int, moves := PackedStringArray()) -> void:
	field.set_clock(-1.0)
	# 确认重开时取消旧局正在等待的动画，旧局不能再给新棋盘写入分数。
	if playback and playback.is_valid(): playback.kill()
	playback = null
	sfx.stop()
	blast.reset()
	black_hole.reset()
	full_clear = false
	_clear_drag()
	result_waiting = false
	next_board = PackedInt32Array()
	first = -1
	second = -1
	progress = 0.0
	duration = 0.0
	settle_time = 0.0
	transfer_time = 0.0
	roll_lead = 0.0
	cadence = 1.0
	auto_on = false
	auto_wait = 0.0
	game_seed = new_seed
	history = moves.duplicate()
	level_start = history.duplicate()
	state = Stage.PLAYING
	steps = 0
	created = []
	triggered = []
	bonus = 0
	fever = false
	spend_age = -1.0
	score = 0
	max_chain = 0
	best_clear = 0
	win_age = 0.0
	chain = 0
	fire_level = 0.0
	fire_drift = 0.0
	fire_decay = 0.0
	points = 0
	cursor_cell = -1
	hover_head = -1
	hover_tail = -1
	for lift in lifts:
		lift.height = 0.0
		lift.speed = 0.0
	cleared.clear()
	before_clear = PackedInt32Array()
	tally.clear()
	took_record = false
	board = PackedInt32Array()
	suggestion = []
	hover = -1
	last_button = -1
	modal = ""
	return_modal = ""
	selected = -1
	pressed = -1
	hinting = false
	active = false
	phase = ""
	var data := _query(history)
	if not data.is_empty():
		board = data.board
		suggestion = data.hint
		steps = int(data.steps)
		goal = int(data.goal)
		stage = int(data.level)
		stage_count = int(data.levels)
		level_options = data.level_options
		state = int(data.state) as Stage
		has_next = data.has_next
		fever_chain = int(data.fever_chain)
		gem_values = PackedInt32Array(data.values)
		score = int(data.score)
		_load_results()
	queue_redraw()

func _center(i: int) -> Vector2:
	return START + Vector2(i % 8, floori(i / 8.0)) * CELL + Vector2(23,23)

func _index(pos: Vector2) -> int:
	if not BOARD.has_point(pos):
		return -1
	var rc := Vector2i((pos-START) / CELL)
	return rc.y * 8 + rc.x

func _neighbors(a: int, b: int) -> bool:
	if a < 0 or b < 0 or a>=64 or b>=64:
		return false
	return absi(a%8-b%8) + absi(floori(a/8.0)-floori(b/8.0)) == 1

func _select(i: int) -> void:
	if _ended(): return
	hinting = false
	if i == selected or i == -1:
		selected = -1
	elif _neighbors(selected,i):
		_swap(selected,i)
	else:
		selected = i
		focus_age = 0.0
		_sound("pick")
	queue_redraw()

# 棋盘扭曲和金色核心共用全消的时间，重开或进入补位立即停用。
func _sync_field() -> void:
	var t := -1.0
	if full_clear and phase in ["award","clear"]:
		t = progress*duration + (AWARD_TIME if phase=="clear" else 0.)
	field.set_clock(t)

func _animate(name_: String, seconds: float) -> void:
	phase = name_
	duration = seconds
	progress = 0.0
	_sync_field()
	cue_index = -1
	_audio_frame()
	queue_redraw()
	playback = create_tween()
	playback.set_speed_scale(_play_rate())
	playback.tween_method(_frame,0.0,1.0,seconds)
	await playback.finished

func _frame(t: float) -> void:
	progress = t
	_sync_field()
	_audio_frame()
	queue_redraw()

# 消失顺序和落子共用同一份时间表。计分和下一轮仍以 C++ 给出的棋盘为准。
func _plan_fall() -> void:
	before_clear = board
	if full_clear:
		# 黑洞已经吸空整盘，新一盘从顶部开始依次下落。
		fall.prepare(cleared,created,gold_eclipse.delays)
		roll_lead = 0.0
		return
	fall.prepare(cleared,created,black_hole.delays if black_hole.active() else blast.delays)
	# 保持落子与交换的原有相对节拍。计分从第一颗真正消失时开始。
	roll_lead = 0.0 if blast.active() else clampf(settle_time+TOTAL_TAIL-fall.duration-.02,0.0,CLEAR_TIME-.045)

# 本轮的每一颗宝石依次亮起，蓝框同步累加。最后一项始终以 C++ 给的分值为准。
func _prepare_wave(wave: Dictionary) -> void:
	chain = int(wave.chain)
	bonus = int(wave.bonus)
	fever = wave.fever
	points = int(wave.points)+bonus
	created = wave.created.map(func(v): return int(v))
	triggered = wave.triggered.map(func(v): return int(v))
	cleared = wave.clear.map(func(v): return int(v))
	# 全清包括彩虹组合与第五轮 FEVER。只改变表现，计分与棋盘沿用后端结果。
	full_clear = cleared.size()==64
	if full_clear:
		blast.reset()
		black_hole.reset()
	else:
		blast.prepare(self,cleared,triggered,false)
		if blast.active(): black_hole.reset()
		else: black_hole.prepare(self,cleared,triggered)
	best_clear = maxi(best_clear,cleared.size())
	took_record = chain > max_chain
	max_chain = maxi(max_chain,chain)
	tally.clear()
	# 全屏时按行跳分，最多八拍。奖励单列，不再乘一遍连锁。
	group_size = ceili(cleared.size()/8.0)
	var subtotal := 0
	for j in cleared.size():
		subtotal += gem_values[board[cleared[j]] % NAMES.size()]
		if (j+1)%group_size==0 or j+1==cleared.size():
			tally.append(subtotal)
	tally[-1] = int(wave.points/float(chain))

	# 只按本次交换的消除轮次提速。1X 第一拍间隔约 333 ms，随后逐轮缩短，接近 133 ms。
	var decay := pow(.72,maxi(0,chain-1))
	cadence = .40+.60*decay
	beat = minf(POINT_INTERVAL,1.16/maxi(1,tally.size()-1))*cadence
	if full_clear or blast.active():
		beat = .108*cadence
	settle_time = 2.0*POINT_INTERVAL*(.55+.45*decay)
	# 首轮乘积展示约 0.43 秒，再用 0.25 秒等速入账。连续消除时略缩短。
	transfer_time = .25*NORMAL_RATE*(.85+.15*decay)

# 显示中的总分与未入账分数共用同一个整数，逐帧保证两者的和不变。
func _transfer() -> int:
	if phase!="fall" or transfer_time<=0.0: return 0
	var t := clampf((progress*duration-roll_lead)/transfer_time,0.0,1.0)
	return floori(points*t)

func _swap(a: int,b: int) -> void:
	if _ended(): return
	active = true
	cursor_cell = -1
	from_selection = a == selected
	hinting = false
	selected = -1
	first = a
	second = b
	var moves := history.duplicate()
	moves.append(str(a))
	moves.append(str(b))
	var data := _query(moves)
	if data.is_empty():
		auto_on = false
		_clear_drag()
		active = false
		return
	will_match = data.accepted
	if not will_match: auto_on = false
	# 后端已算完这一步，连锁期间预览的是最终棋盘的下一对。
	suggestion = data.hint
	next_board = data.board
	if drag_from >= 0:
		# 松手时沿当前姿态继续，未归位的邻格和最后要交换的那颗共用一段收尾。
		var slide := DRAG_SLIDE*(1.0-drag_weights.dot(_lane(b)))
		await _animate("swap",maxf(.016,slide)+(DRAG_GLINT if will_match else DRAG_WAIT))
		if not will_match: await _animate("return",.175)
		_clear_drag()
	else:
		await _animate("swap",SWAP_TIME if will_match else .30)
		if not will_match: await _animate("return",RETURN_TIME)
	if will_match:
		history = moves
		steps = int(data.steps)
		if steps==0:
			hinting = false
			auto_on = false
		spend_age = 0.0
		var temp := board[a]
		board[a] = board[b]
		board[b] = temp
		for wave in data.rounds:
			_prepare_wave(wave)
			var hold := FORMULA_HOLD*cadence
			if full_clear or blast.active(): hold = maxf(.32,.44*cadence)
			var count_time := beat*(tally.size()-1)+hold
			# 高连锁时给七个字母留出一轮完整的跳动时间。
			if full_clear: count_time = maxf(count_time,1.02)
			await _animate("count",count_time)
			await _animate("award",AWARD_TIME)
			_plan_fall()
			await _animate("clear",GoldEclipse.DURATION-AWARD_TIME if full_clear else CLEAR_TIME-roll_lead)
			board = wave.after
			# 总分和消除可重叠，补位仍从第一颗消失时开始。
			await _animate("fall",maxf(roll_lead+fall.duration,settle_time+TOTAL_TAIL))
			score += points
			points = 0
		# 最后一轮补位结束才熄火。余焰在 1X 下的 0.32 秒内收完，不阻塞下一步。
		fire_decay = fire_level/.24
		chain = 0
		board = data.board
		score = int(data.score)
		state = int(data.state) as Stage
		has_next = data.has_next
		# 一次操作可能有多轮消除。等最后一轮入账再判胜，达标后无需重排或等待下一步。
		if _ended():
			auto_on = false
			hinting = false
			suggestion = []
			if state==Stage.FAILED: _sound("finish")
			_record()
			result_waiting = modal!="" and modal!="结算中"
			if not result_waiting: _show_result()
		elif data.shuffled:
			await _animate("shuffle",.6)
	phase = ""
	active = false
	queue_redraw()

func _level_row(i: int) -> Rect2:
	return Rect2(158,100+42*i,324,38)

func _hit(pos: Vector2) -> int:
	if modal=="选择关卡":
		for i in level_options.size():
			if _level_row(i).has_point(pos): return FIRST_LEVEL_ROW+i
		for id in [4,8]:
			var r := _key_box(id)
			r.size.y += KEY_DEPTH[id]
			if r.has_point(pos): return id
		return -1
	if not modal and LEVEL_HEADER.has_point(pos-PANEL_OFFSET): return PICK_LEVEL
	if modal in ["重新开始","本局结束"] and Rect2(254,258,132,31).has_point(pos):
		return PICK_LEVEL
	if not modal: pos -= PANEL_OFFSET
	elif modal=="挑战成功": pos -= _win_offset()
	# 键帽按下时会向下移动，底座也属于按钮的点击区域。
	for i in BUTTONS.size():
		if (i in [4,8]) != (modal!=""): continue
		if i==8 and modal not in ["游戏规则","重新开始","本局结束"]: continue
		var target := _key_box(i)
		target.size.y += KEY_DEPTH[i]
		if target.has_point(pos): return i
	return -1

func _key_box(id: int) -> Rect2:
	if modal=="选择关卡": return Rect2(326 if id==4 else 158,345,156,32)
	if id==4 and modal=="挑战成功": return WIN_KEY
	if id==4 and modal in ["游戏规则","重新开始","本局结束"]: return Rect2(327,305,136,30)
	return BUTTONS[id]

func _show_result() -> void:
	result_waiting = false
	win_age = 0.0
	modal = "挑战成功" if state==Stage.CLEARED else "本局结束"

func _dismiss() -> void:
	# 结算后棋盘已锁定。点空白或按 Esc 时保留操作入口，确认按钮负责换关或重试。
	if modal in ["挑战成功","本局结束"]: return
	if modal=="后端连接失败" and board.is_empty(): return
	modal = return_modal if modal=="选择关卡" else ""
	return_modal = ""
	hover = -1
	if result_waiting and not modal: _show_result()
	queue_redraw()

func _button(n: int) -> void:
	_cancel_pointer()
	match n:
		PICK_LEVEL:
			if level_options.is_empty(): return
			return_modal = modal
			picked_level = stage
			modal = "选择关卡"
		0:
			if not _ended():
				selected = -1
				hinting = not hinting
			elif active:
				modal = "结算中"
			else:
				_show_result()
		1: modal = "重新开始"
		2:
			rule_page = 0
			modal = "游戏规则"
		3: modal = "本地排行"
		4:
			match modal:
				"选择关卡": _start(game_seed,_level_route(picked_level))
				"挑战成功": _advance()
				"本局结束","重新开始","后端连接失败": _start(game_seed,level_start)
				_: _dismiss()
		8:
			if modal=="选择关卡":
				_dismiss()
			elif modal=="游戏规则":
				rule_page = (rule_page+1)%3
			elif modal in ["本局结束","重新开始"]:
				_start(randi_range(1,999999))

		5:
			crt_on = not crt_on
			_save_display()
		6:
			sound_on = not sound_on
			if not sound_on:
				sfx.stop()
			_save_display()
		7:
			speed_index = (speed_index+1)%SPEEDS.size()
			# 原地调整当前动画的时间流速，无需重播或重新结算。
			if playback and playback.is_valid():
				playback.set_speed_scale(_play_rate())
		_:
			if modal=="选择关卡" and n>=FIRST_LEVEL_ROW and n<FIRST_LEVEL_ROW+level_options.size():
				picked_level = n-FIRST_LEVEL_ROW+1
	_sound("button",SPEEDS[speed_index]*.34+.66 if n==7 else 1.0)
	hover = -1
	cursor_cell = -1
	last_button = -1
	pressed = -1
	queue_redraw()

func _clear_drag() -> void:
	drag_from = -1
	drag_to = -1
	drag_delta = Vector2.ZERO
	drag_goal = Vector4.ZERO
	drag_weights = Vector4.ZERO
	drag_velocity = Vector4.ZERO
	drag_aim = -1
	drag_progress = 0.0

func _cancel_pointer() -> void:
	if pressed>=0: Input.set_default_cursor_shape(Input.CURSOR_ARROW)
	pressed = -1
	last_button = -1
	if drag_from >= 0 and not active:
		active = true
		await _animate("cancel",.060+.085*drag_progress)
		_clear_drag()
		phase = ""
		active = false
	queue_redraw()

# 越过点击容差后开始跟手。偏移从按下点算，抓住边缘也不会突然跳到宝石中心。
func _drag_to(pos: Vector2) -> void:
	var diff := pos-origin
	if drag_from < 0:
		if diff.length() < DRAG_START: return
		drag_from = pressed
		selected = -1
		hinting = false
		_sound("pick")
	var home := _center(drag_from)
	# 边缘外只有少量阻力位移，不让宝石越过棋盘。
	if not BOARD.has_point(home+Vector2(signf(diff.x)*CELL,0)):
		diff.x = clampf(diff.x*.16,-5.0,5.0)
	if not BOARD.has_point(home+Vector2(0,signf(diff.y)*CELL)):
		diff.y = clampf(diff.y*.16,-5.0,5.0)
	# 只沿主方向交换，斜着拖时给上次方向留一小段容差。
	var along_x := absf(diff.x)>absf(diff.y)
	if drag_aim>=0 and absf(absf(diff.x)-absf(diff.y))<5.0:
		along_x = absi(drag_aim-drag_from)==1
	var step := Vector2(signf(diff.x),0) if along_x else Vector2(0,signf(diff.y))
	var amount := minf(CELL,diff.dot(step))
	drag_delta = step*amount
	drag_aim = _index(home+step*CELL) if amount>.01 else -1
	drag_to = drag_aim if amount>=DRAG_COMMIT else -1
	# 斜向附近逐渐移交让位量，释放判定仍然只选一个相邻格。
	var ax := absf(diff.x)
	var ay := absf(diff.y)
	var horizontal := smoothstep(-.32,.32,(ax-ay)/maxf(1.0,maxf(ax,ay)))
	drag_goal = Vector4.ZERO
	drag_goal[0 if diff.x<0 else 1] = minf(ax/CELL,1.0)*horizontal
	drag_goal[2 if diff.y<0 else 3] = minf(ay/CELL,1.0)*(1.0-horizontal)
	queue_redraw()

func _lane(cell: int) -> Vector4:
	var lane := Vector4.ZERO
	if _neighbors(drag_from,cell): lane[LANES.find(cell-drag_from)] = 1.0
	return lane

func _follow_drag(delta: float) -> void:
	if drag_weights==drag_goal and drag_velocity==Vector4.ZERO: return
	# 临界阻尼的解析更新。沿用上一帧速度，帧率变化时也能平稳转向，不会往复弹动。
	var speed := 42.0
	var decay := exp(-speed*delta)
	var error := drag_weights-drag_goal
	var tangent := drag_velocity+error*speed
	drag_weights = drag_goal+(error+tangent*delta)*decay
	drag_velocity = (drag_velocity-tangent*(speed*delta))*decay
	if drag_weights.distance_squared_to(drag_goal)<.000001 and drag_velocity.length_squared()<.001:
		drag_weights = drag_goal
		drag_velocity = Vector4.ZERO
	drag_progress = clampf(drag_weights.dot(Vector4.ONE),0.0,1.0)
	queue_redraw()

func _release_gem(start: int, pos: Vector2) -> void:
	if drag_from>=0:
		_drag_to(pos)
		if drag_to>=0 and BOARD.has_point(pos-BOARD_OFFSET):
			_swap(start,drag_to)
		else:
			_cancel_pointer()
		return
	# 很快的甩动可能在相邻两帧之间就松手了。
	var diff := pos-origin
	if diff.length()<DRAG_COMMIT:
		_select(start)
	elif BOARD.has_point(pos-BOARD_OFFSET):
		var step := Vector2(signf(diff.x),0) if absf(diff.x)>absf(diff.y) else Vector2(0,signf(diff.y))
		var destination := _index(_center(start)+step*CELL)
		if destination>=0:
			# 两帧之间完成的快速甩动从原格开始，保留完整的错身过程。
			drag_from = start
			drag_to = destination
			drag_delta = Vector2.ZERO
			selected = -1
			_swap(start,destination)

func _input(event: InputEvent) -> void:
	if event is InputEventKey and event.pressed and not event.echo:
		if event.keycode == KEY_F11:
			var win := get_window()
			win.mode = Window.MODE_WINDOWED if win.mode == Window.MODE_FULLSCREEN else Window.MODE_FULLSCREEN
			return
		if event.keycode == KEY_C:
			_button(5)
			return
		if event.keycode==KEY_G and modal in ["","重新开始","本局结束","挑战成功"]:
			_button(PICK_LEVEL)
			return
		if modal=="选择关卡":
			var code: Key = event.keycode
			if code in [KEY_UP,KEY_DOWN]:
				picked_level = 1+posmod(picked_level-1+(1 if code==KEY_DOWN else -1),level_options.size())
			elif code>=KEY_1 and code<KEY_1+level_options.size():
				picked_level = code-KEY_1+1
			elif code not in [KEY_ESCAPE,KEY_ENTER,KEY_KP_ENTER,KEY_SPACE]:
				return
			queue_redraw()
		match event.keycode:
			KEY_F2:
				if not active and not modal: _start(4)
			KEY_RIGHT, KEY_LEFT:
				if modal=="游戏规则":
					rule_page = posmod(rule_page+(1 if event.keycode==KEY_RIGHT else -1),3)
					queue_redraw()
			KEY_ESCAPE:
				_cancel_pointer()
				if modal: _dismiss()
				else:
					auto_on = false
					selected = -1
					hinting = false
					queue_redraw()
			KEY_ENTER, KEY_KP_ENTER, KEY_SPACE:
				if modal: _button(4)
			KEY_A:
				if not modal and not _ended() and pressed<0 and last_button<0 and event.get_modifiers_mask()==0:
					auto_on = not auto_on
					auto_wait = AUTO_GAP
					selected = -1
					hinting = false
					cursor_cell = -1
					_sound("button",1.24 if auto_on else .86)
					queue_redraw()
			KEY_H:
				if not modal: _button(0)
			KEY_R:
				if not modal: _button(1)
			KEY_F1:
				if not modal: _button(2)
			KEY_L:
				if not modal: _button(3)
		return
	var can_play := not active and not modal and not _ended()
	if event is InputEventMouseMotion:
		var pos := _logical(event.position)
		if pressed>=0 and can_play:
			_drag_to(pos)
			Input.set_default_cursor_shape(Input.CURSOR_DRAG if drag_from>=0 else Input.CURSOR_POINTING_HAND)
			return
		var over := _hit(pos)
		if hover != over:
			hover = over
			queue_redraw()
		var board_pos := pos-BOARD_OFFSET
		var cell := _index(board_pos) if can_play else -1
		cursor_cell = cell if not hinting else -1
		var hand := over>=0 or cell>=0
		Input.set_default_cursor_shape(Input.CURSOR_POINTING_HAND if hand else Input.CURSOR_ARROW)
	if event is InputEventMouseButton and event.button_index == MOUSE_BUTTON_LEFT:
		var pos := _logical(event.position)
		if event.pressed:
			# 在棋盘按下即可接管。正在结算的交换依旧完整走完。
			if not modal and BOARD.has_point(pos-BOARD_OFFSET):
				auto_on = false
			cursor_cell = -1
			origin = pos
			pressed = _index(pos-BOARD_OFFSET) if can_play else -1
			last_button = _hit(pos)
			hover = last_button
			queue_redraw()
			return
		var clicked := _hit(pos)
		var btn := last_button
		var start := pressed
		pressed = -1
		last_button = -1
		if drag_from>=0:
			Input.set_default_cursor_shape(Input.CURSOR_POINTING_HAND if BOARD.has_point(pos-BOARD_OFFSET) else Input.CURSOR_ARROW)
		queue_redraw()
		if clicked >= 0 and btn == clicked:
			_button(clicked)
		elif modal:
			if clicked == -1 and btn == -1:
				_dismiss()
		elif start >= 0 and can_play:
			_release_gem(start,pos)

func _rank_file() -> String:
	return "res://save/scores-L%d.json" % stage

func _load_results() -> void:
	results.clear()
	if FileAccess.file_exists(_rank_file()):
		var old = JSON.parse_string(FileAccess.get_file_as_string(_rank_file()))
		if old is Array:
			for s in old:
				if (s is float or s is int) and s >= 0 and results.size() < 5:
					results.append(int(s))

func _record() -> void:
	results.append(score)
	results.sort()
	results.reverse()
	if results.size() > 5:
		results.resize(5)
	var file := FileAccess.open(_rank_file(), FileAccess.WRITE)
	if file:
		file.store_string(JSON.stringify(results))

func _sound(cue: String, pitch := 1.0, gain_db := 0.0) -> void:
	if sound_on: sfx.play(cue,pitch,gain_db)

# 和当前动画共用时钟，切速时不重新排队。静音也更新位置，重新打开不会补播旧音。
func _audio_frame() -> void:
	var elapsed := progress*duration
	var rate := _play_rate()
	match phase:
		"swap":
			var drag := drag_from>=0
			var hit := duration-(DRAG_GLINT if will_match else DRAG_WAIT) if drag else duration*.73
			if cue_index<0:
				cue_index = 0
				if hit/rate>.055: _sound("swipe",1.0 if speed_index==0 and not drag else 1.26)
			if cue_index==0 and elapsed>=hit:
				cue_index = 1
				if will_match: _sound("snap",1.0,-2.0 if rate>1.0 else 0.0)
		"return":
			if cue_index<0:
				cue_index = 0
				_sound("back")
		"count":
			var index := _tally_index()
			if index>cue_index:
				cue_index = index
				var gain := -7.5 if beat/rate<.12 else -5.5
				var heavy := full_clear or blast.active()
				if not heavy or index%2==0 or index==tally.size()-1:
					_sound("note",sfx.pitch_for(index,chain),gain-1.5 if heavy else gain)
		"award":
			if cue_index<0:
				cue_index = 0
				if not full_clear and not blast.active(): _sound("award",1.0,-5.0)
		"clear":
			# 只在点火瞬间触发一声。多颗炸弹共享声道，避免爆音。
			if (full_clear or blast.active()) and cue_index<0:
				cue_index = 0
				_sound("blast",.90 if full_clear or blast.power>1 else 1.025,-1.25 if fever else 0.0)
		"fall":
			# 只在最后一分转入时响一次，达标也不叠加第二声。
			if cue_index<0 and _transfer()==points:
				cue_index = 0
				_sound("bank",1.0,-5.5)

func _exit_tree() -> void:
	sfx.stop()

func _draw() -> void:
	# 绘制和鼠标命中共用同一组偏移，弹窗仍使用整个画布。
	idle_draws.clear()
	var shake := _win_shake() if modal=="挑战成功" else Vector2.ZERO
	var kick := Vector2.ZERO
	if blast.active() and phase in ["clear","fall"]:
		kick = blast.recoil(_blast_clock())
	_move_origin(BOARD_OFFSET+shake+kick)
	if not field.plane.visible: _grid(self)
	if not board.is_empty():
		_draw_board()
	_move_origin(PANEL_OFFSET+shake)
	_draw_score()
	_move_origin(Vector2.ZERO)
	if modal:
		_draw_panel()
	idle_layer.visible = not idle_draws.is_empty()
	if idle_layer.visible: idle_layer.queue_redraw()

func _grid(target) -> void:
	target._block(BOARD.grow(9),Color(0.08,0.02,0.035,0.62),6)
	target._block(BOARD.grow(7),Color("9f5546"),6)
	target._block(BOARD.grow(6),Color("392730"),5)
	target._block(BOARD.grow(4),Color("17171f"),4)
	target._block(BOARD.grow(1),Color("0e0e17"),2)
	for row in 8:
		for col in 8:
			var pos := START + Vector2(col,row)*CELL + Vector2.ONE
			var base := Color("272632") if (col+row)%2==0 else Color("201f2b")
			target._block(Rect2(pos,Vector2(44,44)),base,2)
			target.draw_rect(Rect2(pos+Vector2(2,0),Vector2(40,1)),Color(0.72,0.63,0.69,0.055))
	for corner in [Vector2(38,28),Vector2(413,28),Vector2(38,403),Vector2(413,403)]:
		target._glint(corner,1,Color("ed9a65"))

# 左侧计分板使用低饱和度石墨灰。
const PANEL_FACE := Color("283035")
const PANEL_WELL := Color("181e22")
const PANEL_TEXT := Color("f4f4ef")
const PANEL_LABEL := Color("bdc9cc")
const PANEL_SHADOW := Color("0c1114")

func _case(r: Rect2, color: Color) -> void:
	_block(Rect2(r.position+Vector2(0,2),r.size),PANEL_SHADOW,5)
	_block(r,color,5)

func _wordmark() -> void:
	_case(Rect2(443,14,158,22),Color("065f9e"))
	# 标题白字和短投影都在蓝条中心，标题外的文字继续用原字体。
	var label := Rect2(485,15.5,74,18)
	draw_texture_rect(icons.wordmark,Rect2(label.position+Vector2(1.5,1.5),label.size),false,Color("092b44"))
	draw_texture_rect(icons.wordmark,label,false,Color("f7fbfc"))

func _target(shown: int) -> void:
	_case(Rect2(443,39,158,72),Color("103850"))
	var focus := not modal and hover==PICK_LEVEL
	_cn("第%d关" % stage,467,50,Color("91dcff"),2,1)
	_cn(STAGE_NAMES[stage-1],517,50,PANEL_TEXT,2,1)
	_block(Rect2(553,41,43,18),Color("087fc6" if focus else "215b7d"),3)
	_cn("选关",574,50,HONEY if focus else PANEL_TEXT,2,1)
	var center := Vector2(472,83)
	draw_circle(center+Vector2(1,2),22,Color("0b1b29"))
	draw_circle(center,22,Color("295977"))
	draw_circle(center,20,Color("101f2c"))
	var icon := gems[STAGE_ICONS[stage-1]]
	var badge := Rect2(center-Vector2(19,19),Vector2(38,38))
	draw_texture_rect(icon,Rect2(badge.position+Vector2(0,2),badge.size),false,Color(.015,.01,.03,.58))
	draw_texture_rect(icon,badge,false,Color.WHITE)
	_case(Rect2(502,61,92,43),Color("192125"))
	draw_texture_rect(icons.threshold,Rect2(530.5,66,36,10),false,Color("0d1215"))
	draw_texture_rect(icons.threshold,Rect2(530,65,36,10),false,PANEL_TEXT)
	var value := str(goal)
	if value.length()>3: value = value.insert(value.length()-3,",")
	_readout(value,Vector2(548,88),3,Color("63ebbb" if goal>0 and shown>=goal else "ff5149"),.72,1.8)

func _tally_index() -> int:
	return mini(tally.size()-1, floori(progress*duration/beat+.00001))

func _blue() -> int:
	return tally[_tally_index()] if phase == "count" else 0

func _red() -> int:
	return chain if phase == "count" else 0

func _pending() -> int:
	return points-_transfer() if phase in ["award","clear","fall"] else 0

# 振幅按屏幕像素计。动作期间沿用计分回弹，空闲时把数字交给独立的绘制层。
func _readout(s: String, at: Vector2, scale: float, tint: Color, amplitude: float, delay: float, age := -1.0, power := 1.0, tilt := 1.0) -> void:
	if float_numbers:
		idle_draws.append(_float_digits.bind(s,at+offset,roundi(18*scale),tint,amplitude,delay))
	else:
		_pop_number(s,at,scale,tint,age,power,tilt)

func _draw_idle() -> void:
	for paint in idle_draws:
		paint.call()

# 整行缓慢起伏，每个字符比前一个晚约 0.10 秒。返回值以屏幕像素计。
const FLOAT_AMPLITUDE := 1.96
func _float_y(t: float, i: int, amplitude: float, delay: float) -> float:
	var drift := 1.12*sin(t*.82-1.05)
	return drift + amplitude*sin(t*2.62+delay-i*.26)

func _paint_digit(canvas: Node2D, digit: String, base: Vector2, size: int, tint: Color, dy: float) -> void:
	canvas.draw_set_transform(Vector2(0,dy*.5),0,Vector2(.5,.5))
	_digit_shadow(canvas,digit,base,size,tint.a)
	canvas.draw_string(font_number,base,digit,HORIZONTAL_ALIGNMENT_LEFT,-1,size,tint)
	canvas.draw_string(font_number,base+Vector2.RIGHT,digit,HORIZONTAL_ALIGNMENT_LEFT,-1,size,tint)

func _float_digits(s: String, at: Vector2, size: int, tint: Color, amplitude: float, delay: float) -> void:
	var width := font_number.get_string_size(s,HORIZONTAL_ALIGNMENT_LEFT,-1,size).x
	var base := (at*2.0+Vector2(-(width+1)*.5,(font_number.get_ascent(size)-font_number.get_descent(size))*.5)).round()
	for i in s.length():
		var dy := idle_strength*_float_y(idle_time,i,amplitude,delay)
		_paint_digit(idle_layer,s[i],base,size,tint,dy)
		base.x += font_number.get_string_size(s[i],HORIZONTAL_ALIGNMENT_LEFT,-1,size).x

func _draw_score() -> void:
	float_numbers = not modal and phase in ["","swap","return"]
	draw_rect(Rect2(435,0,174,432),PANEL_FACE)
	for x in [435,608]:
		draw_rect(Rect2(x,0,1,432),Color("11181d"))
	for x in [436,607]:
		draw_rect(Rect2(x,0,1,432),Color("39505c"))
	_wordmark()
	var shown := score + _transfer()
	_target(shown)
	_total(shown)
	_formula()
	_controls()

func _total(shown: int) -> void:
	_case(Rect2(443,116,158,39),PANEL_WELL)
	_block(Rect2(486,118,111,34),PANEL_FACE,4)
	_cn("得分",465,135,PANEL_TEXT,2,1)
	# 每位用同一个整数宽度，避免整串测宽和逐位取整产生不同的字距。
	var digits := str(shown)
	var size := 81
	var step := font_number.get_string_size("0",HORIZONTAL_ALIGNMENT_LEFT,-1,size).x
	while size>36 and step*digits.length()>202:
		size -= 9
		step = font_number.get_string_size("0",HORIZONTAL_ALIGNMENT_LEFT,-1,size).x
	var center := offset+Vector2(541.5,134.5)
	if modal:
		# 弹窗要盖住侧栏，沿用同样的字位，在底层先画总分。
		_total_digits(self,digits,center,size,step)
		draw_set_transform(offset)
	else:
		idle_draws.append(_total_digits.bind(idle_layer,digits,center,size,step))

func _total_digits(canvas: Node2D, digits: String, center: Vector2, size: int, step: float) -> void:
	var pen := (center*2.0+Vector2(-(step*digits.length()+1)*.5,(font_number.get_ascent(size)-font_number.get_descent(size))*.5)).round()
	for i in digits.length():
		var dy := _float_y(idle_time,i,.62,-1.15)
		_paint_digit(canvas,digits[i],pen,size,PANEL_TEXT,dy)
		pen.x += step

# 正值表示弹起，负值表示落下时的压缩。每颗宝石报分后都有一次小回弹。
func _point_pulse(t: float) -> float:
	if t < .038: return lerpf(.46,1.0,smoothstep(0.0,.038,t))
	if t < .122: return lerpf(1.0,-.40,smoothstep(.038,.122,t))
	if t < .185: return lerpf(-.40,.20,smoothstep(.122,.185,t))
	return .20*(1.0-smoothstep(.185,.258,t))

# 倍率的冲击比基础分更明显，收小时略微越过原尺寸，再弹回一次。
func _chain_pulse(t: float) -> float:
	if t < .046: return lerpf(.54,1.0,smoothstep(0.0,.046,t))
	if t < .125: return lerpf(1.0,-.48,smoothstep(.046,.125,t))
	if t < .195: return lerpf(-.48,.24,smoothstep(.125,.195,t))
	return .24*(1.0-smoothstep(.195,.285,t))

enum Figure { BASE, CHAIN, PRODUCT }

func _score_digits(s: String, at: Vector2, scale: int, age: float, kind: Figure) -> void:
	# 基础分的回弹跟随本轮报分间隔，避免下一个数打断前一次落地。
	if phase=="count" and kind==Figure.BASE and age>=0.0:
		age *= maxf(1.0,.31/beat)
	if age < 0.0 or age >= .32:
		_number(s,at.x,at.y,scale,PANEL_TEXT,1)
		return
	var size := 18*scale
	var width := font_number.get_string_size(s,HORIZONTAL_ALIGNMENT_LEFT,-1,size).x
	var base := (at*2+Vector2(-(width+1)*.5,(font_number.get_ascent(size)-font_number.get_descent(size))*.5)).round()
	var turn := -1.0 if chain%2==1 else 1.0
	var resetting := phase!="count" and kind!=Figure.PRODUCT
	if resetting: turn = -turn
	# 一起撑开字距，每一位再错开少许，放大时也能分清相邻的数字。
	var spread := _chain_pulse(age) if kind==Figure.CHAIN else _point_pulse(age)
	for i in range(1,mini(3,s.length())):
		var delayed := age-i*.019
		spread = maxf(spread,_chain_pulse(delayed) if kind==Figure.CHAIN else _point_pulse(delayed))
	spread = maxf(0.0,spread)
	var swing := -1.0
	if kind==Figure.BASE and phase=="count" and _tally_index()%2==1:
		swing = 1.0
	var poses: Array[Transform2D] = []
	var pens := PackedVector2Array()
	for i in s.length():
		var advance := font_number.get_string_size(s[i],HORIZONTAL_ALIGNMENT_LEFT,-1,size).x
		var center := Vector2(base.x+advance*.5,at.y*2)
		var t := age-mini(i,2)*.019
		var pulse := _chain_pulse(t) if kind==Figure.CHAIN else _point_pulse(t)
		var up := maxf(0.0,pulse)
		var squash := maxf(0.0,-pulse)
		var zoom := Vector2.ONE
		var shift := Vector2.ZERO
		var angle := 0.0
		match kind:
			Figure.BASE:
				zoom += Vector2(.31*up+.13*squash,.60*pulse)
				angle = swing*(.148 if i%2==0 else .074)*pulse
				shift = Vector2(-(6.0+11.0*(s.length()-1-i))*spread,-6.5*pulse)
			Figure.CHAIN:
				zoom += Vector2((.48 if s.length()==1 else .27)*pulse,.66*pulse)
				angle = turn*(.26 if s.length()==1 else .18)*pulse
				shift = Vector2((10+13*i)*spread,-7.0*pulse)
			Figure.PRODUCT:
				zoom += Vector2(.29*up+.12*squash,.40*pulse)
				angle = (-.095 if i%2==0 else -.035)*pulse
				shift = Vector2((i-(s.length()-1)*.5)*11*spread,-5.0*pulse)
		if resetting:
			# 乘积从上方弹出时，两个零向左右让开。
			zoom.y = 1.0+.44*pulse
			shift = Vector2((-12 if kind==Figure.BASE else 12)*spread,.5*pulse)
		var pose := Transform2D(angle,zoom*.5,0.0,offset+(center+shift)*.5)
		poses.append(pose)
		pens.append(base-center)
		draw_set_transform_matrix(pose)
		_digit_shadow(self,s[i],base-center,size,1.0,up,zoom,angle)
		base.x += advance
	# 所有阴影都在字面下方，避免后一个数字的投影盖到前一个数字。
	for i in s.length():
		draw_set_transform_matrix(poses[i])
		for j in 2:
			draw_string(font_number,pens[i]+Vector2(j,0),s[i],HORIZONTAL_ALIGNMENT_LEFT,-1,size,PANEL_TEXT)
	draw_set_transform(offset)

func _factor(value: int, left: bool, age: float, shake: float) -> void:
	var digits := str(value)
	var scale := 4 if digits.length()<=2 else 3
	var width := font_number.get_string_size(digits,HORIZONTAL_ALIGNMENT_LEFT,-1,18*scale).x*.5
	var x := 508.0-width*.5 if left else 535.0+width*.5
	if float_numbers:
		_readout(digits,Vector2(x,205.5),scale,PANEL_TEXT,FLOAT_AMPLITUDE,0.0 if left else -.04)
	else:
		var t := idle_time*45.0 + (0.0 if left else 2.2)
		var jitter := Vector2(sin(t),sin(t*1.34)) * shake
		_score_digits(digits,Vector2(x,205.5)+jitter,scale,age,Figure.BASE if left else Figure.CHAIN)

# “几连”表示这一次同时消掉几颗。乘数仍表示同一步触发的第几轮。
const STREAK_COLORS := [Color("fff5df"),Color("74dcff"),Color("60efbb"),Color("e7a1ff"),Color("ffcf56")]
# Fusion Pixel 12px 的全角“！”只用到前 4 列，末尾 8 列空白不参与居中。
const STREAK_TRAILING_SPACE := 8.0 / 12.0

func _streak_name(n: int) -> String:
	if n==64: return "全消！"
	if n>=20: return str(n)+"连！"
	var digits := "零一二三四五六七八九"
	if n<10: return digits[n]+"连！"
	var tens := floori(n/10.0)
	return (digits[tens] if tens>1 else "")+"十"+(digits[n%10] if n%10 else "")+"连！"

func _streak(n: int, elapsed: float) -> void:
	var level := clampi(n-3,0,4)
	var label := _streak_name(n)
	var power := fire_level/3.0
	var phase_wave := fire_drift*18.0
	var drift := Vector2(sin(phase_wave*1.37),cos(phase_wave*1.7))*power*1.55
	var scale := (.5+level*.044)*(1.0+.065*_kick(elapsed))
	var tilt := .047*sin(phase_wave)*power
	var size := 36
	var width := font_cn.get_string_size(label,HORIZONTAL_ALIGNMENT_LEFT,-1,size).x - size*STREAK_TRAILING_SPACE
	# 先按字面和加粗的 1 像素定中心，再围绕这个中心缩放、摇动。
	var pen := Vector2(-(width+1)*.5,(font_cn.get_ascent(size)-font_cn.get_descent(size))*.5).round()
	draw_set_transform(offset+Vector2(522,175.5)+drift,tilt,Vector2.ONE*scale)
	for d in [Vector2(2,4),Vector2(-1,2),Vector2(3,1),Vector2(-1,-1),Vector2(2,-1)]:
		draw_string(font_cn,pen+d,label,HORIZONTAL_ALIGNMENT_LEFT,-1,size,Color("211727"))
	for i in 2:
		draw_string(font_cn,pen+Vector2(i,0),label,HORIZONTAL_ALIGNMENT_LEFT,-1,size,STREAK_COLORS[level])
	draw_set_transform(offset)


func _formula() -> void:
	var elapsed := progress*duration
	_case(Rect2(443,160,158,86),PANEL_WELL)
	var shake := 0.0
	if fire_level > 0.0:
		var strength := 1.0
		if phase == "count":
			strength += .095*_kick(elapsed-_tally_index()*beat)
			shake = .085*fire_level*fire_level*strength
		blue_fire.paint(self,Vector2(448,191),fire_level,strength,fire_drift)
		red_fire.paint(self,Vector2(532,191),fire_level,strength,fire_drift)
	# 最后一个完整乘式停稳后，乘积出现和两侧归零发生在同一帧。
	if phase == "count":
		if bonus>0:
			_pop_number("FEVER" if fever else "PERFECT",Vector2(522,175),3.0,HONEY,elapsed)
		else:
			_streak(cleared.size(),elapsed)
	var pending := _pending()
	var reset_age := -1.0
	if phase=="award": reset_age = elapsed
	if phase=="clear": reset_age = AWARD_TIME+elapsed
	if phase=="fall" and elapsed<roll_lead:
		reset_age = AWARD_TIME+CLEAR_TIME-roll_lead+elapsed
	if pending>0:
		_score_digits(str(pending),Vector2(522,174.5),4 if pending<10000 else 3,reset_age,Figure.PRODUCT)
	_case(Rect2(448,191,64,32),BASE_BOX)
	_case(Rect2(532,191,64,32),CHAIN_BOX)
	var blue_age := -1.0
	var red_age := -1.0
	if phase == "count":
		blue_age = elapsed-_tally_index()*beat
		red_age = elapsed
	elif reset_age>=0.0:
		blue_age = reset_age
		red_age = reset_age
	_factor(_blue(),true,blue_age,shake)
	_factor(_red(),false,red_age,shake)
	# 像素字体的 X 两端有短直笔。按实际字面居中，补偿左侧字距。
	_number("X",523,206.5,60.0/18.0,Color("f4433b"))
	_cn("基础分",480,235,PANEL_LABEL)
	_cn("连锁",564,235,PANEL_LABEL)

func _controls() -> void:
	var elapsed := progress*duration
	var record_age := elapsed-.06 if phase=="count" and took_record else -1.0
	_stat(254,"剩余步数",steps,SKY if steps>3 else HONEY,true)
	_stat(298,"最高连锁",max_chain,SCARLET,false,record_age)
	if hinting and not _ended() and active and phase not in ["","cancel"] and _valid_hint() and not next_board.is_empty():
		_hint_preview()
	else:
		_key(0,"结算" if _ended() else ("收起" if hinting else "提示"),Color("26896e" if hinting else "ed8a0e"))
	_key(1,"重开",Color("e6453c"))
	_key(2,"规则",Color("45525a"))
	_key(3,"排行",Color("45525a"))
	draw_rect(Rect2(445,390,154,1),Color("182125"))
	_option(5,"device-tv",crt_on)
	_option(6,"volume-2" if sound_on else "volume-x",sound_on)
	_key(7,RATE_LABELS[speed_index],RATE_COLORS[speed_index])

func _hint_preview() -> void:
	_key(0,"",Color("26896e"))
	var center: Vector2 = BUTTONS[0].get_center()
	if hover==0: center.y += KEY_DEPTH[0]-1 if last_button==0 else -1
	var a := int(suggestion[0])
	var b := int(suggestion[1])
	_cn("下一步",center.x,center.y-12,PANEL_TEXT,2,1)
	center.y += 9
	_stone(int(next_board[a]),center-Vector2(15,0),20)
	_stone(int(next_board[b]),center+Vector2(15,0),20)
	var axis := (_center(b)-_center(a))/CELL
	var side := Vector2(-axis.y,axis.x)
	for k in range(-3,4):
		draw_rect(Rect2(center+axis*k,Vector2(1,1)),PANEL_TEXT)
	for k in [1,2]:
		for sign_ in [-1,1]:
			draw_rect(Rect2(center+axis*(3-k)+side*k*sign_,Vector2(1,1)),PANEL_TEXT)

func _stat(top: int, label: String, n: int, tint: Color, is_steps: bool, record_age := -1.0) -> void:
	_case(Rect2(504,top,97,37),PANEL_WELL)
	_cn(label.left(2),523,top+12,PANEL_TEXT,2,1)
	_cn(label.right(2),523,top+25,PANEL_TEXT,2,1)
	var well := Rect2(541,top+4,56,29)
	_block(well,PANEL_FACE,4)
	var at := Vector2(569,top+17)
	if is_steps and spend_age>=0.0:
		_spend(well,spend_age,n,tint)
	elif is_steps:
		# 只有 -1 弹出，露出的步数保持原尺寸。
		_readout(str(n),at,4,tint,.76,2.5)
	else:
		_readout(str(n),at,4,tint,.76,3.5,record_age,.64)

# 每次有效交换只触发一次。白字先弹出，短暂停留后缩小，最后露出新步数。
func _spend(well: Rect2, t: float, n: int, tint: Color) -> void:
	var at := well.get_center()-Vector2(0,1.5)
	var reveal := smoothstep(SPEND_TIME-.055,SPEND_TIME,t)
	if reveal>0.0: _number(str(n),at.x,at.y,4,tint,1)
	var red := Color("f2453d")
	_block(well,Color(red,1.0-reveal),4)
	if t<.24:
		for i in 8:
			var u := clampf((t-.012*(i%3))/.205,0.0,1.0)
			var dir := Vector2.RIGHT.rotated(i*TAU/8.0+.27)
			var point := at+dir*Vector2(33,21)*(1.0-pow(1.0-u,3.0))
			var side := (5.0+i%3)*sin(PI*pow(u,.72))
			draw_set_transform(offset+point,dir.angle()+u*3.0)
			draw_rect(Rect2(-Vector2.ONE*side*.5,Vector2.ONE*side),Color(red,.94*(1.0-u*u)))
		draw_set_transform(offset)
	var appear := smoothstep(.012,.093,t)
	var fade := smoothstep(.414,.515,t)
	var zoom := appear*(1.0-fade)
	if zoom<=0.0: return
	var bounce := _kick(t-.042)
	draw_set_transform(offset+at-Vector2(0,1.15*bounce+2*fade),-.075*bounce,Vector2.ONE*(.90*zoom+.20*bounce)*.5)
	var size := 72
	var width := font_number.get_string_size("-1",HORIZONTAL_ALIGNMENT_LEFT,-1,size).x
	var base := Vector2(-(width+1)*.5,(font_number.get_ascent(size)-font_number.get_descent(size))*.5).round()
	_digit_shadow(self,"-1",base,size,1.0)
	for i in 2:
		draw_string(font_number,base+Vector2(i,0),"-1",HORIZONTAL_ALIGNMENT_LEFT,-1,size,PANEL_TEXT)
	draw_set_transform(offset)

func _key(id: int,s: String,tint: Color) -> void:
	var r := _key_box(id)
	var focus := hover==id and ((id in [4,8])==(modal!=""))
	var held := focus and last_button==id
	var large := id in [0,1,4,8]
	var depth: int = KEY_DEPTH[id]
	var travel := depth-1 if held else (-1 if focus else 0)
	# 底座固定，悬停抬高一像素，按下时键帽贴近底座。
	_block(Rect2(r.position+Vector2(0,depth+1),r.size),PANEL_SHADOW,5)
	_block(Rect2(r.position+Vector2(0,depth),r.size),tint.darkened(.49),5)
	r.position.y += travel
	var face := tint.lightened(.08) if focus and not held else tint
	_block(r,face,5)
	draw_rect(Rect2(r.position+Vector2(5,0),Vector2(r.size.x-10,1)),face.lightened(.14))
	var middle := r.get_center()
	if id==7:
		_rate_mark(s,middle)
	else:
		_cn(s,middle.x,middle.y,PANEL_TEXT,3 if large else 2,1)

# 三档用单箭头、带两条短线的箭头和双箭头区分。图案和数字作为一组居中。
func _rate_mark(label: String, center: Vector2) -> void:
	var arrow_width: int = [7,11,13][speed_index]
	var width := font_number.get_string_size(label,HORIZONTAL_ALIGNMENT_LEFT,-1,36).x*.5
	var left := roundf(center.x-(arrow_width+3+width)*.5)
	var tip := Vector2(left+arrow_width-1,center.y)
	var ink: Color = [Color("9ce6ff"),Color("ffe394"),Color("fff1ce")][speed_index]
	if speed_index==1:
		for dy in [-2,1]:
			draw_rect(Rect2(left,center.y+dy,4,2),ink)
	if speed_index==2: _chevron(tip-Vector2(6,0),ink)
	_chevron(tip,ink)
	_number(label,left+arrow_width+3+width*.5,center.y,2,IVORY)

func _chevron(tip: Vector2, tint: Color) -> void:
	for k in range(-4,5):
		draw_rect(Rect2(tip.x-abs(k)-2,tip.y+k,3,1),tint)

func _option(id: int,symbol: String,enabled: bool) -> void:
	var r := _key_box(id)
	if hover==id and not modal:
		_block(r,Color(1.,1.,1.,.085),3)
	var c := PANEL_TEXT if enabled else Color("96a4a9")
	var x := r.position.x
	var y := r.get_center().y
	_icon(symbol,Vector2(x+8,y),12,c)
	if id==5:
		_number("CRT",x+27,y,2,c)
	else:
		_cn("音效",x+29,y,c)
	_block(Rect2(r.end.x-10,y-4,8,8),PANEL_SHADOW,2)
	var led := Color("7bd5af" if enabled else "4a585e")
	_block(Rect2(r.end.x-9,y-3,6,6),led,1)

func _text(s: String, at: Vector2, _pixels: int, color: Color, opacity := 1.0) -> void:
	var alpha := Color(color,opacity)
	var w := font_cn.get_string_size(s,HORIZONTAL_ALIGNMENT_LEFT,-1,24).x/2
	_block(Rect2(at.x-w/2-6,at.y-10,w+12,20),Color(0.04,0.035,0.065,0.84*opacity),3)
	_type(font_cn,s,at,24,alpha,2,1)

func _focus(i: int, hint := false, opacity := 1.0) -> void:
	# 复用棋盘的切角和铜边，内侧略带宝石本身的颜色。
	var at := _center(i)
	var r := Rect2(at-Vector2(22,22),Vector2(44,44))
	var held := i == pressed
	var light := .38 if held else (.65 if hint else .86+.12*sin(focus_age*4.2))
	var rim := Color("915447").lerp(Color("ffb674"),light)
	var seat := Color("24202d").lerp(Color(COLORS[board[i]%NAMES.size()]),.11 if held else .19)
	rim.a = opacity
	seat.a = opacity
	_block(r,rim.darkened(.32),2)
	_block(Rect2(r.position,r.size-Vector2(0,2)),rim,2)
	_block(r.grow(-1),Color(Color("382637"),opacity),2)
	_block(r.grow(-2),seat,2)
	draw_rect(Rect2(at.x-17,at.y-22,18,1),rim.lightened(.35))

func _stone(color_id: int,at: Vector2,size := 40.0,alpha := 1.0) -> void:
	var tex := gems[color_id]
	var bounds := Vector2.ONE*size
	var top_left := at-bounds*.5
	# 下落时保留半个逻辑像素的精度，交给双倍分辨率画布采样。
	var rect := Rect2(top_left if phase=="fall" else top_left.round(),bounds)
	var uv := Rect2(0,0,80,80)
	# 新生宝石从上边缘逐行露出，不会覆盖边框。
	if rect.position.y < START.y:
		var crop := START.y - rect.position.y
		if crop >= bounds.y: return
		rect.position.y += crop
		rect.size.y -= crop
		uv.position.y = crop*80.0/bounds.y
		uv.size.y -= uv.position.y
	var shadow := rect
	shadow.position.y += 2.0
	draw_texture_rect_region(tex,shadow,uv,Color(0.015,0.01,0.03,0.58*alpha))
	draw_texture_rect_region(tex,rect,uv,Color(1,1,1,alpha))

# 展示宝石沿自身中心倾斜、抬起或翻转，实际格子及命中范围始终不变。
func _spark(at: Vector2, size: Vector2, tint: Color, angle := 0.0) -> void:
	draw_set_transform(offset+at,angle)
	draw_texture_rect(star,Rect2(-size*.5,size),false,tint)
	draw_set_transform(offset)

func _picked(i: int) -> void:
	var at := _center(i)
	var gem := int(board[i])
	if i == pressed:
		_focus(i)
		_pose(gem,at+GRIP_LIFT,Vector2.ONE*GRIP_SCALE,GRIP_TILT,.10,5)
	elif i == selected:
		var lift := smoothstep(0.0,.085,focus_age)
		var kick := _kick(focus_age)
		var sway := sin(4.2*focus_age)
		_focus(i)
		at.y -= 4.0*lift + 2.8*kick + .65*sway
		var z := 1.0+.09*lift+.09*kick
		_pose(gem,at,Vector2(z,z),-.064*lift-.11*kick+.029*sway,.11,5)
		var sparkle := sin(PI*clampf(focus_age/.4,0.0,1.0))
		if sparkle>0.0:
			_spark(at+Vector2(13,-10),Vector2(22,22)*sparkle,IVORY,.36*focus_age)

# 拖动、松手、撤回都在同一对轨迹上取位置，松手时从画面上最后一帧接着走。
func _draw_drag() -> void:
	var home := _center(drag_from)
	var front := int(board[drag_from])
	var weights := drag_weights
	var held := 1.0
	var glint := -1.0
	if phase=="cancel":
		held = 1.0-smoothstep(.0,1.0,progress)
		weights *= held
	elif phase=="swap":
		var elapsed := progress*duration
		var slide := duration-(DRAG_GLINT if will_match else DRAG_WAIT)
		var u := clampf(elapsed/slide,.0,1.0)
		var advance := smoothstep(.0,1.0,u)+.72*u*(1.0-u)*(1.0-u)
		weights = weights.lerp(_lane(second),advance)
		held = 1.0-smoothstep(0.0,minf(duration,slide+.034),elapsed)
		if will_match: glint = (elapsed-slide+.015)/(DRAG_GLINT+.015)
	elif phase=="return":
		weights = _lane(second)*(1.0-smoothstep(.0,1.0,progress))
		held = 0.0
	# 过弯时两颗邻石各自退回或让位，避免在中心叠成一颗。
	var total := clampf(weights.dot(Vector4.ONE),0.0,1.0)
	var low := START+Vector2.ONE*20.0
	var high := BOARD.end-Vector2.ONE*20.0
	for k in 4:
		var other: int = drag_from+LANES[k]
		if not _neighbors(drag_from,other): continue
		var dest := _center(other)
		if weights[k]<.0001:
			_stone(int(board[other]),dest)
			continue
		var u := weights[k]*(1.0-.85*(total-weights[k]))
		var normal := ((dest-home)/CELL).orthogonal()
		var curve := sin(PI*u)
		var across := lerpf(u,smoothstep(.045,.955,u),.44)
		var back := (dest.lerp(home,across)-normal*curve*14.0).clamp(low,high)
		_pose(int(board[other]),back,Vector2.ONE*(1.0-.12*curve),.09*curve,-.16*curve,2.0,0.0)
	var travel := Vector2(weights.y-weights.x,weights.w-weights.z)
	var axis := travel.normalized()
	var side := axis.orthogonal()
	var t := clampf(absf(travel.x)+absf(travel.y),0.0,1.0)
	var arch := sin(PI*t)
	var bend := side*arch*minf(1.0,travel.length()*3.0)
	var lead := (home+travel*CELL+bend*9.0+GRIP_LIFT*held).clamp(low,high)
	_pose(front,lead,Vector2.ONE*lerpf(1.0,GRIP_SCALE,held),-.10*arch+GRIP_TILT*held,
		.10*held+.055*arch,2.0+3.0*held+1.5*arch,held)
	if glint>=0.0: _landing_glint(front,_center(second),axis,side,glint)

# 前景宝石从手指按住或鼠标选中的姿态起步，后景宝石沿另一侧让开。
# 两颗宝石只改变绘制位置。落稳后 _swap 才更新格子、步数和分数。
func _draw_exchange() -> void:
	var returning := phase=="return"
	var a := _center(second if returning else first)
	var b := _center(first if returning else second)
	var axis := (b-a)/CELL
	var side := Vector2(axis.y,-axis.x)
	if returning: side = -side
	# 靠边时让弧度较大的那一颗向棋盘内部绕行。
	if (a-BOARD.get_center()).dot(side)>3*CELL: side = -side
	var edge := (BOARD.get_center()-a).dot(side)>3*CELL
	var front := int(board[first])
	var rear := int(board[second])
	var t := progress
	var launch := .025 if returning else .15
	var land := .68 if returning else .73
	var strength := .72 if returning else 1.0

	# 蓄力、加速越过中线、触地后略过目标，再收回格心。
	var pull := 0.0 if returning else smoothstep(0.0,launch,t)*(1.0-smoothstep(launch,.34,t))
	var u := clampf((t-launch)/(land-launch),0.0,1.0)
	var arch := sin(PI*u)*smoothstep(0.0,.13,u)*strength
	var hit := smoothstep(land-.13,land,t)*(1.0-smoothstep(land,land+.16,t))
	var settle := smoothstep(land,land+.15,t)*(1.0-smoothstep(land+.15,1.0,t))
	var travel := smoothstep(0.0,1.0,u)-.050*pull+(.057*hit-.012*settle)*strength
	var grip := 0.0 if returning else 1.0-smoothstep(0.0,.33,t)
	var held := grip if from_selection else 0.0
	var pressed_lift := grip-held
	var lead := a.lerp(b,travel)+side*(15.0*arch)+Vector2(0,pressed_lift-4.0*held)
	var other := b.lerp(a,travel)-side*((8.0 if edge else 12.5)*arch)+GRIP_LIFT*held

	# 顺运动方向略微拉长。接触时短暂压缩，随即恢复原来的像素轮廓。
	var stretch := .07*arch-.075*pull-.105*hit*strength+.028*settle
	var shape := Vector2(1.0+stretch,1.0-.72*stretch)
	if axis.y!=0: shape = Vector2(shape.y,shape.x)
	var turn := axis.cross(side)*(.225*arch-.115*pull-.095*hit+.025*settle)
	var back_zoom := shape*(1.0-.14*arch+(GRIP_SCALE-1.0)*held)
	var fore_zoom := shape*(1.0+.13*arch+.09*held)-Vector2(.03,.09)*pressed_lift
	_pose(rear,other,back_zoom,-turn*.72+GRIP_TILT*held,.10*held-.16*arch,2.0+3.0*held,1.0-grip*.3)
	_pose(front,lead,fore_zoom,turn-.064*held-.035*pressed_lift,.11*held+.13*arch+.09*hit,
		2.0+6.0*arch+3.0*held-pressed_lift,1.0+1.3*arch)
	if will_match and not returning and t>land-.06:
		_landing_glint(front,b,axis,side,(t-land+.06)/(1.06-land))

# 一束短反光和两粒同色碎光只在有效交换时出现，先于加分文字收住。
func _landing_glint(id: int, at: Vector2, axis: Vector2, side: Vector2, t: float) -> void:
	var flash := sin(PI*pow(clampf(t,0.0,1.0),.72))
	var tint := Color(COLORS[id%NAMES.size()]).lerp(IVORY,.5)
	var facet := at+axis*10.0+side*9.0
	_spark(facet,Vector2(24,21)*flash,Color(IVORY,.94*flash),axis.angle()+.16)
	for direction: int in [-1,1]:
		var point := at+axis*(14+6*t)+side*direction*(4+9*t)
		var size := 1.0+roundf(flash*1.35)
		draw_rect(Rect2(point.round(),Vector2.ONE*size),Color(tint,.90*flash))

# 同一列的每颗宝石都有自己的起跑时间，到位就停。
func _falling(i: int, gem: int, at: Vector2) -> void:
	at.y -= CELL*fall.remaining(i,progress*duration-roll_lead)
	_stone(gem,at)

func _draw_board() -> void:
	if (hinting or auto_on) and (not active or phase.is_empty()) and _valid_hint():
		for i in suggestion:
			_focus(int(i),true)
	if drag_from>=0 and not active:
		_block(Rect2(_center(drag_from)-Vector2(21,21),Vector2(42,42)),Color("171721"),2)
		for k in 4:
			var other: int = drag_from+LANES[k]
			var show := smoothstep(.22,.66,drag_weights[k])
			if show>0.0 and _neighbors(drag_from,other): _focus(other,true,show)
	var moving := phase in ["swap","return"]
	var scoring := phase in ["count","award","clear"]
	var focus := pressed if pressed>=0 else selected
	if drag_from>=0 or (active and selected<0) or modal or _ended(): focus = -1
	# 第二次点按期间保留第一颗的抬起姿态，松手即可接上交换。
	var held_neighbor := selected if focus==pressed and _neighbors(selected,pressed) else -1
	for i in 64:
		if drag_from>=0 and (i==drag_from or _neighbors(drag_from,i)): continue
		if moving and (i==first or i==second): continue
		if scoring and i in cleared: continue
		if i==focus or i==held_neighbor: continue
		var at := _center(i)
		var gem := int(board[i])
		if phase == "fall" and fall.distance[i]>0:
			_falling(i,gem,at)
			continue
		var lift := lifts[i].height
		if lift>0.0 and phase!="fall":
			# 同一高度控制位移、放大、倾斜、亮度和投影，一起回到静止状态。
			var zoom := Vector2.ONE*(1.0+.073*lift)
			_pose(gem,at-Vector2(0,3.0*lift),zoom,.068*lift,.085*lift,2.0+2.55*lift,lift)
		else:
			_stone(gem,at)
	if held_neighbor>=0: _picked(held_neighbor)
	if focus>=0: _picked(focus)
	if scoring or phase=="fall": _draw_wave()
	if drag_from>=0: _draw_drag()
	elif moving: _draw_exchange()
	if phase == "shuffle":
		_text("棋盘已重排", Vector2(226,216),16,Color("ffe9bf"))

func _blast_clock() -> float:
	return progress*duration+(CLEAR_TIME-roll_lead if phase=="fall" else 0.0)

func _draw_wave() -> void:
	if full_clear and phase!="count":
		# 收分和清空跨两个阶段使用同一时钟。新棋盘一旦出现，旧棋盘结束绘制。
		if phase=="award" or phase=="clear":
			var t := progress*duration+(AWARD_TIME if phase=="clear" else 0.)
			gold_eclipse.draw_clear(self,t)
			_perfect_word(t)
		return
	# 消除与补位共用时钟，跨阶段时保留吸入、翻转或爆破进度。
	if phase=="clear" or phase=="fall":
		var clock := _blast_clock()
		if blast.active():
			# 暂时压暗未消除的格子，计分栏始终保持原亮度。
			var dim := .21*(1.0-smoothstep(.025,.20,clock))
			if dim>.001: draw_rect(BOARD,Color(.043,.026,.09,dim))
			for j in cleared.size():
				var cell := int(cleared[j])
				if cell in created and phase=="fall": continue
				blast.shatter(self,j,cell,before_clear[cell],clock-fall.vanish_time(j))
			blast.paint(self,clock)
			return
		for j in cleared.size():
			var cell := int(cleared[j])
			if cell in created and phase=="fall": continue
			var age := clock-fall.vanish_time(j)
			if black_hole.active():
				black_hole.swallow(self,j,before_clear[cell],_center(cell),age)
			elif age<FallPlan.FLIP_TIME:
				_flip_out(int(before_clear[cell]),_center(cell),maxf(0.0,age/FallPlan.FLIP_TIME))
		if black_hole.active(): black_hole.paint(self,clock)
		return
	for j in cleared.size():
		var cell := int(cleared[j])
		var gem := int(board[cell])
		var at := _center(cell)
		var age := (progress*duration-floori(j/float(group_size))*beat)/cadence
		if phase == "award": age = 1.0
		var jump := sin(PI*clampf(age/POINT_INTERVAL,0.0,1.0))
		var light := smoothstep(-.045,.04,age)
		var z := 1.0+.065*light+.11*_kick(age)
		var heat := .17*light+.19*jump
		if phase=="award" and blast.active():
			var draw_in := smoothstep(.0,1.0,progress)
			var near := 1.0-smoothstep(.0,.093,blast.delays[j])
			at -= blast.vectors[j]*3*draw_in
			z -= near*.33*draw_in
			heat += (near*.52-.1)*draw_in
		_pose(gem,at-Vector2(0,2.0*light+4.2*jump),Vector2(z,z),-.12*jump,heat,3+2.5*jump)
	if phase=="award":
		if blast.active(): blast.charge(self,progress)
		elif black_hole.active(): black_hole.paint(self,(progress-1.0)*duration)
	if phase!="count": return
	if full_clear:
		_perfect_word()
		return
	if not blast.active(): _special_burst()
	var last := _tally_index()
	for j in range(maxi(0,last-2),last+1):
		var age := (progress*duration-j*beat)/cadence
		if age>=LABEL_LIFE: continue
		var begin := j*group_size
		var end := mini(begin+group_size,cleared.size())
		var at := _center(cleared[floori((begin+end-1)*.5)])
		if cleared.size()==64: at.x = BOARD.get_center().x
		var k := smoothstep(0.0,LABEL_LIFE,age)
		at.y -= 25.0 + 7.0*k
		var alpha := 1.0-smoothstep(.19,LABEL_LIFE,age)
		var gain := tally[j]-(tally[j-1] if j>0 else 0)
		_gem_points("+"+str(gain),at,age,Color(IVORY.lerp(SKY,.50*k),alpha))

# 彩虹继续在计分时闪烁，箭头改在计分结束后收束。
func _special_burst() -> void:
	var t := clampf(progress*duration/(.48*cadence),0.0,1.0)
	if t>=1.0: return
	var strength := sin(PI*t)
	var reach := 1.0-pow(1.0-t,3.0)
	for i in triggered:
		var p := _center(i)
		var kind := floori(board[i]/6.0)
		if kind==4:
			for j in 16:
				var pos := p+Vector2.from_angle(j*TAU/16)*roundf(9+reach*112)
				if not BOARD.grow(-5).has_point(pos): continue
				var tint := Color(COLORS[j%6])
				_glint(pos.round(),2 if t<.48 else 1,Color(tint,strength))

# 与计分栏共用 m6x11plus。字号 144 时七个字母的字面都是 48 × 88，
# 按实际笔画中心排版，避开等宽字末尾的空白。坐标缩为一半以保留像素网格。
func _perfect_word(pull_time := -1.0) -> void:
	const WORD := "PERFECT"
	const SIZE_PX := 144
	const PEN := Vector2(-24,44)
	const STEP := 35.0
	const STAGGER := .074
	const FLIGHT := .262
	var jumping := pull_time<0.
	var t := progress if jumping else 1.
	var enter := 1.-pow(1.-clampf(t/.105,0.,1.),3.)
	var opacity := smoothstep(0.,.055,t)
	var scale_in := lerpf(.76,1.,enter)
	var shade := smoothstep(0.,.11,t)
	if jumping: draw_rect(BOARD,Color(.037,.044,.066,.36*shade))
	var center := BOARD.get_center()
	for i in WORD.length():
		# 第一段保留原来的逐字起跳、压脚和投影。最后一个字母落地才开始吸入。
		var age := t-.062-STAGGER*i
		var air := clampf(age/FLIGHT,0.,1.)
		var arc := 4.*air*(1.-air)
		var press := sin(PI*clampf((age-FLIGHT)/.061,0.,1.))
		var stretch := Vector2(1.+.045*press,1.+.095*arc-.085*press)
		var shift := Vector2((i-3)*STEP*scale_in,3.*shade+7.*(1.-enter)-19.*arc+1.8*press)
		var tilt := .054*sin(4.3*t-.87*i)
		var zoom := stretch*scale_in*.5
		var cast := Vector2(.5,5.+1.8*arc)
		var alpha := opacity
		if not jumping:
			# 同一批字母从当前位置卷入中心，F 先被吸走，P 和 T 最后抵达。
			var order := absf(float(i-3))
			var delay := .076*order+(.022 if i>3 else 0.)
			var u := clampf((pull_time-delay)/(.355+.059*order),0.,1.)
			if u>=1.: continue
			var k := pow(u,1.64)
			var lift := sin(PI*u)
			shift.y -= (16. if i==3 else 3.)*lift
			shift.x *= 1.+.045*sin(PI*clampf(pull_time/.32,0.,1.))
			shift = shift.rotated(-k*(1.04+.61*k))*(1.-k)
			tilt -= k*(1.13+.11*order)
			zoom *= Vector2(1.-.22*k,1.+.12*lift)*(1.-k)
			cast *= 1.-k
			alpha *= 1.-smoothstep(.82,1.,u)
			if alpha<.01: continue
		var at := center+shift
		draw_set_transform(offset+at+cast,tilt,zoom)
		draw_string(font_number,PEN,WORD[i],HORIZONTAL_ALIGNMENT_LEFT,-1,SIZE_PX,Color(.009,.017,.023,.89*alpha))
		draw_set_transform(offset+at,tilt,zoom)
		var uv := Rect2(50*i,90*ink_row,50,90)
		draw_texture_rect_region(perfect_ink,Rect2(-25,-45,50,90),uv,Color(1,1,1,alpha))
	draw_set_transform(offset)

# 整个分值绕同一中心弹出。深色细边把浅色笔画和宝石高光隔开。
func _gem_points(label: String, at: Vector2, age: float, tint: Color) -> void:
	var kick := .94*_kick(age)
	var zoom := Vector2(1.0+.17*kick,1.0+.24*kick)
	var width := font_number.get_string_size(label,HORIZONTAL_ALIGNMENT_LEFT,-1,GEM_SCORE_SIZE).x
	var pen := Vector2(-(width+1)*.5,(font_number.get_ascent(GEM_SCORE_SIZE)-font_number.get_descent(GEM_SCORE_SIZE))*.5).round()
	draw_set_transform(offset+at-Vector2(0,1.6*kick),-.096*kick,zoom*.5)
	var edge := Color(.03,.055,.14,.94*tint.a)
	for d in [Vector2(-2,0),Vector2(3,0),Vector2(0,-2),Vector2(0,5)]:
		draw_string(font_number,pen+d,label,HORIZONTAL_ALIGNMENT_LEFT,-1,GEM_SCORE_SIZE,edge)
	draw_string(font_number,pen+Vector2(-1,3),label,HORIZONTAL_ALIGNMENT_LEFT,-1,GEM_SCORE_SIZE,Color(.03,.31,.69,tint.a))
	for i in 2:
		draw_string(font_number,pen+Vector2(i,0),label,HORIZONTAL_ALIGNMENT_LEFT,-1,GEM_SCORE_SIZE,tint)
	draw_set_transform(offset)

# 沿用翻转消除。收窄到侧面后直接消失，让补位只表现位置变化。
func _flip_out(id: int, at: Vector2, t: float) -> void:
	if t>=1.0: return
	var flip := smoothstep(.13,.78,t)
	var arc := sin(PI*clampf(t/.8,0.0,1.0))
	var pos := at + Vector2(12*flip,-2.0-6.0*arc)
	var angle := -.14*arc+.45*flip
	if flip<.985:
		var zoom := Vector2(1.065+.08*arc-.22*flip,1.065*(1.0-flip))
		_pose(id,pos,zoom,angle,.17*(1.0-flip),4.0*(1.0-flip))

# 胜利弹窗按真实时间播放，快进对局也能看清结算。
const ARRIVAL := .20

func _win_shake() -> Vector2:
	var t := win_age-ARRIVAL
	if t<0.0 or t>=.23: return Vector2.ZERO
	var impact := pow(1.0-t/.23,2.0)
	return (Vector2(sin(t*100.0)*2.7,cos(t*87.0)*4.5)*impact*2.0).round()*.5

func _win_offset() -> Vector2:
	var y := 0.0
	if win_age<ARRIVAL:
		var t := win_age/ARRIVAL
		y = lerpf(364.0,-7.0,1.0-pow(1.0-t,2.2))
	elif win_age<ARRIVAL+.105:
		y = -7.0*(1.0-smoothstep(ARRIVAL,ARRIVAL+.105,win_age))
	return Vector2(0,roundf(y*2.0)*.5)+_win_shake()

# 按字面宽度居中，窄的感叹号向“了”靠拢。单位是画布坐标。
const WIN_X := [273.5,314.5,354.0,381.5]
const TITLE_START := .365
const LETTER_GAP := .036
const LETTER_GROW := .035

# 字从左往右依次跃起，第一轮最高。上行比下行幅度大，落下时给成绩留出空间。
func _cheer_y(t: float, index: int) -> float:
	var age := maxf(0.0,t-.135*index)
	var wave := sin(TAU*age/1.42)
	var height := 8.5 + 1.7*wave + 4.0*exp(-2.0*age)
	return -smoothstep(0.0,.15,age)*wave*height

func _win_title(ink: Color, card_offset: Vector2) -> void:
	idle_layer.draw_set_transform(card_offset)
	var t := win_age - TITLE_START - (WIN_X.size()-1)*LETTER_GAP - LETTER_GROW
	for i in WIN_X.size():
		var age := win_age-TITLE_START-LETTER_GAP*i
		if age<=0.0: continue
		var span := 37.0*smoothstep(0.0,LETTER_GROW,age)
		var dy := _cheer_y(t,i)
		var at := Vector2(WIN_X[i],108.5+dy*.5)-Vector2.ONE*span*.5
		var letter: Texture2D = icons["win-"+str(i)]
		var shadow := Vector2(1.5,3.0-.1*dy)
		idle_layer.draw_texture_rect(letter,Rect2(at+shadow,Vector2.ONE*span),false,Color("090f14"))
		idle_layer.draw_texture_rect(letter,Rect2(at,Vector2.ONE*span),false,ink)

# 成绩只做小幅浮动。每组错开节奏，投影比字面少移动一点，保持像素边缘清晰。
func _win_value(s: String, face: FontFile, center: Vector2, size: int, tint: Color, delay: float) -> void:
	var width := face.get_string_size(s,HORIZONTAL_ALIGNMENT_LEFT,-1,size).x
	if s.ends_with("！"):
		width -= size*STREAK_TRAILING_SPACE
	var pen := (center*2.0+Vector2(-(width+1)*.5,(face.get_ascent(size)-face.get_descent(size))*.5)).round()
	var depth := clampf(size/72.0,.72,1.35)
	var cast := (Vector2(4,6)*depth).round()
	var foot := (Vector2(2,3)*depth).round()
	var t := maxf(0.0,win_age-.32)
	var strength := smoothstep(0.0,.35,t)
	for i in s.length():
		var dy := strength*_float_y(t,i,2.35,delay)
		idle_layer.draw_set_transform(Vector2(0,dy*.34),0,Vector2(.5,.5))
		idle_layer.draw_string(face,pen+cast,s[i],HORIZONTAL_ALIGNMENT_LEFT,-1,size,Color(.005,.009,.025,.81))
		idle_layer.draw_set_transform(Vector2(0,dy*.5),0,Vector2(.5,.5))
		idle_layer.draw_string(face,pen+foot,s[i],HORIZONTAL_ALIGNMENT_LEFT,-1,size,Color(.01,.02,.05,.56))
		for j in 2:
			idle_layer.draw_string(face,pen+Vector2(j,0),s[i],HORIZONTAL_ALIGNMENT_LEFT,-1,size,tint)
		pen.x += face.get_string_size(s[i],HORIZONTAL_ALIGNMENT_LEFT,-1,size).x

func _win_card() -> void:
	var tint := Color("123f38")
	tint.a = .62*smoothstep(.015,.36,win_age)
	draw_rect(Rect2(Vector2.ZERO,SIZE),tint)
	_move_origin(_win_offset())
	var card := Rect2(192,79,256,274)
	_block(Rect2(card.position+Vector2(0,6),card.size),Color("0a1a21"),7)
	# 文字与外边框一起在浅黄和淡紫之间缓慢变色。
	var mix := .5-.5*cos((win_age-.73)*TAU/4.65)
	var ink := Color("fffbb0").lerp(Color("b2acfc"),smoothstep(.18,.82,mix))
	_block(card,ink,7)
	_block(card.grow(-2),Color("192329"),5)
	idle_draws.append(_win_title.bind(ink,offset))
	_block(Rect2(210,139,220,55),Color("10191e"),4)
	_cn("最终得分",244,166,PANEL_LABEL,2,1)
	var score_size := 99 if score<10000 else (81 if score<100000 else 66)
	idle_draws.append(_win_value.bind(str(score),font_number,offset+Vector2(350,165),score_size,PANEL_TEXT,0.0))
	for i in 2:
		var x := 210+i*114
		_block(Rect2(x,201,106,77),Color("303d46"),4)
		_cn("最佳消除" if i==0 else "最高连锁",x+53,218,PANEL_TEXT,2,1)
		_block(Rect2(x+5,231,96,42),Color("172127"),3)
	var best_size := 36 if best_clear<10 or best_clear==64 else 30
	var best_tint: Color = STREAK_COLORS[clampi(best_clear-3,0,4)]
	idle_draws.append(_win_value.bind(_streak_name(best_clear),font_cn,offset+Vector2(263,252),best_size,best_tint,-.85))
	idle_draws.append(_win_value.bind(str(max_chain),font_number,offset+Vector2(377,251),72,SCARLET,-1.7))
	var action: String = "下一关  "+STAGE_NAMES[stage] if has_next else "五关通关  再玩一次"
	_key(4,action,Color("078ae7" if has_next else "158767"))
	_move_origin(Vector2.ZERO)


func _rule_key(x: int, key: String, action: String) -> void:
	_slab(Rect2(x-18,242,36,24),Color("3e4650"),2,4)
	_number(key,x,254,2.5,PANEL_TEXT,1)
	_cn(action,x,282,IVORY,3)

func _draw_rules() -> void:
	if rule_page==1:
		var titles := ["横向火箭","纵向火箭","炸弹","彩虹宝石"]
		var tips := ["横向四连  清一行","纵向四连  清一列","交叉三连  炸开 3×3","五连  换普通宝石清同色"]
		for i in 4:
			var y := 151+40*i
			_sink(Rect2(176,y-18,288,37),PANEL_WELL,3)
			_stone([6,16,19,29][i],Vector2(198,y),32)
			_cn(titles[i],247,y,HONEY,2,1)
			_cn(tips[i],368,y,PANEL_TEXT,2)
		return
	if rule_page==2:
		for i in 3:
			var y := 150+34*i
			_stone([19,6,29][i],Vector2(202,y),29)
			_cn("＋",224,y,PANEL_LABEL)
			_stone([18,19,10][i],Vector2(246,y),29)
			_cn(["双炸弹  炸开 5×5","火箭加炸弹  清三行三列","彩虹加任意特殊宝石  全消"][i],361,y,PANEL_TEXT,2,1)
		_sink(Rect2(176,236,288,59),PANEL_WELL,4)
		_number("FEVER",229,251,2.4,SCARLET)
		_cn("同一步第%d轮起自动全消" % fever_chain,364,251,PANEL_TEXT,2)
		_number("PERFECT",229,278,2.4,HONEY)
		_cn("全消另加 1000 × 关卡数",364,278,PANEL_TEXT,2)
		return
	for i in NAMES.size():
		var x := 205+46*i
		_stone(i,Vector2(x,158),40)
		_number(str(gem_values[i]),x,188,3,HONEY)

	_sink(Rect2(176,205,288,31),Color("18191f"),4)
	_cn("每次消除得分",239,220,IVORY,3)
	_cn("＝",304,220,IVORY,3)
	_cn("基础分",341,220,Color("51c7ff"),3)
	_cn("×",376,220,IVORY,3)
	_cn("连锁轮次",419,220,Color("ff7468"),3)

	# 「显像管」比其他标签多一个字，两侧各留出半个字宽。
	_rule_key(203,"A","自动")
	_rule_key(257,"H","提示")
	_rule_key(311,"R","重开")
	_rule_key(374,"C","显像管")
	_rule_key(437,"F11","全屏")

func _draw_levels() -> void:
	draw_rect(Rect2(Vector2.ZERO,SIZE),Color(.028,.012,.022,.74))
	_slab(Rect2(137,33,366,360),Color("102636"),6,7)
	_block(Rect2(140,36,360,354),Color("276589"),6)
	_block(Rect2(144,40,352,346),Color("19252f"),5)
	_slab(Rect2(156,49,328,42),Color("065f9e"))
	_cn("选择关卡",320,69,IVORY,4,1)
	_glint(Vector2(232,69),2,HONEY)
	_glint(Vector2(408,69),2,HONEY)
	for i in level_options.size():
		var row := _level_row(i)
		var y := row.get_center().y
		var chosen := picked_level==i+1
		var focus := hover==FIRST_LEVEL_ROW+i
		var option: Dictionary = level_options[i]
		var tint := Color("155c80" if chosen else "263a48")
		if chosen: _block(row,HONEY,5)
		_block(row.grow(-1.5) if chosen else row,tint.lightened(.09) if focus else tint,4)
		_stone(STAGE_ICONS[i],Vector2(180,y),29)
		_cn("第%d关" % (i+1),220,y,HONEY if chosen else SKY,2,1)
		_cn(STAGE_NAMES[i],278,y,IVORY,2,1)
		_cn("%d 分" % int(option.goal),364,y,IVORY,2)
		_cn("%d 步" % int(option.steps),443,y,Color("99deff"),2)
	_cn("进入后将放弃当前进度，从所选关卡开始",320,324,PANEL_LABEL,2)
	_key(8,"返回",Color("45525a"))
	_key(4,"进入第%d关" % picked_level,Color("078ae7"))

func _draw_panel() -> void:
	if modal=="选择关卡":
		_draw_levels()
		return
	if modal=="挑战成功":
		_win_card()
		return
	draw_rect(Rect2(Vector2.ZERO,SIZE),Color(.028,.012,.022,.72))
	_slab(Rect2(157,75,326,277),Color("502122"),6,6)
	_block(Rect2(160,78,320,271),Color("932f23"),5)
	_block(Rect2(164,82,312,263),Color("222228"),5)
	_slab(Rect2(171,89,298,37),Color("a92e1e"))
	var heading := modal
	if modal=="游戏规则": heading = ["游戏规则","特殊宝石","组合清场"][rule_page]
	if modal=="本地排行": heading = "第%d关  本地排行" % stage
	if modal=="本局结束": heading = "第%d关  未达标" % stage
	_cn(heading,320,107,IVORY,4 if modal=="游戏规则" else 3,1)
	_glint(Vector2(203,106),2,HONEY)
	_glint(Vector2(437,106),2,HONEY)
	var label := "返回游戏"
	match modal:
		"游戏规则":
			_draw_rules()
			_key(8,["特殊宝石","组合清场","游戏规则"][rule_page],Color("087fc6"))
		"本地排行":
			if results.is_empty():
				_icon("trophy",Vector2(320,187),38,HONEY)
				_cn("完成一局后记录成绩",320,232)
			for i in results.size():
				var y := 152+31*i
				_sink(Rect2(212,y-12,216,25))
				_cn("第 %d 名" % (i+1),257,y,HONEY if i==0 else IVORY)
				_number(str(results[i]),378,y,3,HONEY if i==0 else IVORY)
		"重新开始":
			_cn("当前得分",320,158)
			_number(str(score+_transfer()),320,197,6,HONEY)
			_cn("重试会重置本关，新战役从第一关开始",320,242,IVORY,2)
			label = "重试本关"
			_key(8,"新战役",Color("45525a"))
		"结算中":
			_cn("当前得分",320,158)
			_number(str(score+_transfer()),320,197,6,HONEY)
			_cn("本步连锁结束后显示成绩",320,248)
		"后端连接失败":
			_cn(problem,320,215)
			label = "重试"
		_:
			_cn("最终得分",320,158)
			_number(str(score),320,196,6,HONEY,1)
			_cn("目标 %d 分" % goal,256,237)
			_cn("最高连锁   %d" % max_chain,388,237,IVORY,2)
			label = "重试本关"
			_key(8,"新战役",Color("45525a"))
	if modal in ["重新开始","本局结束"]:
		_slab(Rect2(254,258,132,28),Color("188ed4" if hover==PICK_LEVEL else "065f9e"))
		_cn("选择关卡",320,272,IVORY,2,1)
	_key(4,label,Color("db4635"))

