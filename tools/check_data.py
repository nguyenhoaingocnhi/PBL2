#!/usr/bin/env python3
"""Kiểm tra các tệp TXT của TutorFlow, chỉ đọc. Chạy python tools/check_data.py [thư_mục_data] [--demo]."""
from __future__ import annotations

import argparse
from collections import Counter, defaultdict
from datetime import date, datetime
from pathlib import Path
import re
import sys
import unicodedata

AREAS = {"hai chau", "thanh khe", "lien chieu", "son tra", "ngu hanh son", "cam le", "hoa vang", "hoang sa"}
GRADES = {str(i) for i in range(1, 13)}
CAPACITY = 8
MIN_LESSON_MINUTES = 60
WEEKDAYS = ("t2", "t3", "t4", "t5", "t6", "t7", "cn")
DELETED_PREFIX = "DELETED|"
LOCKED_PREFIX = "LOCKED|"
STUDENT_ID = r"SV[0-9]+"
TUTOR_ID = r"GS[0-9]+"
CLASS_ID = r"LH[0-9]+"
ALIASES = {"toan hoc": "toan", "vat ly": "ly", "vat li": "ly", "li": "ly", "hoa hoc": "hoa",
           "ngu van": "van", "tieng anh": "anh", "anh van": "anh", "sinh hoc": "sinh",
           "lich su": "su", "dia ly": "dia", "dia li": "dia"}


def normalize(text):
    text = unicodedata.normalize("NFD", text.lower().replace("đ", "d"))
    return " ".join("".join(c for c in text if not unicodedata.combining(c)).split())


def subjects(text):
    parts = [normalize(s) for s in text.split(",")]
    return {ALIASES.get(s, s) for s in parts if s}


def fits_grade(subject, grade):
    """Cùng giới hạn với SubjectUtils::fitsGrade cho tên môn đã chuẩn hóa."""
    if grade not in GRADES:
        return False
    level = int(grade)
    if subject == "tieng viet":
        return level <= 5
    if subject in {"van", "ly", "hoa", "sinh", "khoa hoc tu nhien", "giao duc cong dan"}:
        return level >= 6
    if subject in {"tin hoc", "cong nghe"}:
        return level >= 3
    if subject in {"su", "dia"}:
        return level >= 4
    return True


def minutes(clock):
    hour, minute = map(int, clock.split(":"))
    return hour * 60 + minute


def schedule_windows(text, allow_multiple):
    # Hồ sơ có thể ghi nhiều khoảng một thứ; lịch lớp vẫn chỉ có một buổi mỗi thứ.
    result = {}
    if not text:
        return result
    time = r"(?:[01][0-9]|2[0-3]):[0-5][0-9]"
    for part in text.split(","):
        m = re.fullmatch(rf"(t[2-8]|chu nhat|cn)(?: ({time})-({time}))?", normalize(part))
        if not m:
            raise ValueError("Lịch sai định dạng")
        day, start, end = m.groups()
        if day in ("t8", "chu nhat"):
            day = "cn"
        window = (minutes(start or "00:00"), minutes(end or "23:59"), bool(start))
        if (not allow_multiple and day in result) or (start and start >= end):
            raise ValueError("Lặp ngày hoặc giờ kết thúc không sau giờ bắt đầu")
        for previous in result.get(day, []):
            if window[0] < previous[1] and previous[0] < window[1]:
                raise ValueError("Các khung rảnh trong cùng ngày bị trùng")
        result.setdefault(day, []).append(window)
    return result


def schedule(text):
    return {day: windows[0] for day, windows in schedule_windows(text, False).items()}


def free_days(availability, booked):
    """Đếm ngày còn một khoảng trống liên tục đủ cho một buổi học."""
    count = 0
    for day, windows in availability.items():
        day_free = False
        for begin, end, _ in windows:
            cursor = begin
            for start, finish, _ in sorted(booked.get(day, [])):
                if start >= end or cursor >= end:
                    break
                if finish <= cursor:
                    continue
                if start - cursor >= MIN_LESSON_MINUTES:
                    day_free = True
                    break
                cursor = max(cursor, finish)
            if day_free or end - cursor >= MIN_LESSON_MINUTES:
                day_free = True
                break
        count += day_free
    return count


def parse_date(raw):
    try:
        result = datetime.strptime(raw, "%d/%m/%Y").date()
        if 1900 <= result.year <= 2100 and raw == result.strftime("%d/%m/%Y"):
            return result
    except ValueError:
        pass
    raise ValueError("Ngày không hợp lệ")


def number(raw, digits=12):
    if not re.fullmatch(rf"[0-9]{{1,{digits}}}", raw):
        raise ValueError("Số nguyên không hợp lệ")
    return int(raw)


def class_subjects(title):
    plain = normalize(title)
    grades = re.findall(r"^([0-9]{1,2})\s*-", plain) + re.findall(r"\s+(?:lop|khoi) ([0-9]{1,2})$", plain)
    return subjects(re.sub(r"^[0-9]{1,2}\s*-\s*|\s+(?:lop|khoi) [0-9]{1,2}$", "", plain)), grades


def normalize_class(cols):
    """Đưa dòng lớp cũ về 13 cột, giữ cờ khối cũ ở cột 14 nếu có."""
    if len(cols) == 11:
        del cols[6]  # Định dạng này có thêm ngày kết thúc trước cột trạng thái.
    if len(cols) == 10:
        grade = re.search(r"^([0-9]{1,2})\s*-|\s+(?:lop|khoi)\s+([0-9]{1,2})$", normalize(cols[3]))
        cols.extend(((grade[1] or grade[2]) if grade else "", "" if cols[6] == "Cần gia sư" else "legacy"))
    if len(cols) == 12:
        cols.append("")
    locked_by_status = cols[6] in {"Hoàn thành", "Đã khóa"}
    if locked_by_status or cols[6] in {"Đang học", "Chờ xếp lịch"}:
        cols[6] = "Đang mở"
    return locked_by_status


class Audit:
    def __init__(self, folder, demo=False):
        self.folder = folder
        self.demo = demo
        self.today = date(2026, 12, 17) if demo else date.today()
        self.school_year = self.today.year - (self.today.month < 9)
        self.errors = set()
        self.warnings = set()
        self.locked_by_status = set()
        self.requests = {}
        self.conflicting_classes = set()

    def problem(self, key, message, warning=False):
        (self.warnings if warning else self.errors).add(f"{key} · {message}")

    def conflict(self, key, other, message):
        self.conflicting_classes.update((key, other))
        self.problem(key, f"{message} với {other}", warning=not self.demo)

    def check_requests(self, students, needs):
        """Yêu cầu tìm gia sư cũ không chiếm giờ học hoặc cần hợp đồng riêng."""
        for key, row in self.requests.items():
            sid = row[1]
            taught, title_grades = class_subjects(row[3])
            if (sid not in students or not taught or not taught <= needs[sid] or
                    any(g != students[sid][6] for g in title_grades) or
                    (row[10] and row[10] != students[sid][6]) or len(row) == 14 or row[11] or row[12]):
                self.problem(key, f"Yêu cầu cũ không khớp đăng ký của {sid}")
            try:
                schedule(row[4])
                parse_date(row[5])
                number(row[7])
            except ValueError as e:
                self.problem(key, str(e))
        if self.requests:
            print(f"{len(self.requests)} yêu cầu tìm gia sư từ phiên bản cũ · Không tính vào số lớp")

    def check_storage(self):
        """Không diễn giải dữ liệu giữa chừng của một giao dịch như một bộ đã lưu."""
        markers = [f".tutorflow_{state}" for state in ("preparing", "pending", "committed")]
        pending = [name for name in markers if (self.folder / name).exists()]
        if pending:
            self.problem(", ".join(pending), "Còn nhật ký giao dịch. Kiểm tra lại sau khi ứng dụng phục hồi dữ liệu")
        for name in ("student.txt", "tutor.txt", "class.txt", "contracts.txt"):
            if not pending:
                for suffix in (".stage", ".backup"):
                    other = self.folder / (name + suffix)
                    if other.exists() or other.is_symlink():
                        self.problem(other.name, "Tệp giao dịch không có nhật ký. Cần sao lưu và kiểm tra")
        temporary = self.folder / "contracts.txt.tmp"
        if temporary.exists() or temporary.is_symlink():
            self.problem(temporary.name, "Còn tệp tạm, chưa thể ghi sổ thu")

    def load(self, filename, schema):
        rows, separate = {}, {}
        is_class = filename == "class.txt"
        is_ledger = filename == "contracts.txt"
        try:
            path = self.folder / filename
            if path.is_symlink() or not path.is_file():
                self.problem(filename, "Thiếu tệp dữ liệu thông thường hoặc đường dẫn là liên kết")
                return rows, separate
            lines = path.read_text(encoding="utf-8-sig").splitlines()
        except (OSError, UnicodeError):
            self.problem(filename, "Không đọc được tệp UTF-8")
            return rows, separate
        for line_no, line in enumerate(lines, 1):
            # Sổ thu giữ nguyên khoảng trắng và là tệp duy nhất hỗ trợ dòng chú thích.
            if not is_ledger:
                line = line.strip()
            if not line or (is_ledger and line.startswith("#")):
                continue
            # Chỉ class.txt dùng LOCKED|. DELETED| của lớp cũ cũng là một lớp đã khóa.
            marked = line.startswith(DELETED_PREFIX) or (is_class and line.startswith(LOCKED_PREFIX))
            if marked:
                line = line.partition("|")[2]
            cols = line.split("|") if is_ledger else [item.strip() for item in line.split("|")]
            tag = cols.pop(0) if is_ledger else ""
            widths, pattern = schema.get(tag, ((), ""))
            if marked and tag == "P":
                self.problem(f"{filename} #{line_no}", "Phiếu thu chỉ được hủy bằng cờ VOID")
            elif tag not in schema or not cols or not re.fullmatch(pattern, cols[0]):
                self.problem(f"{filename} #{line_no}", "Loại bản ghi hoặc mã không hợp lệ")
            elif len(cols) not in widths:
                self.problem(cols[0], "Sai số cột")
            elif cols[0] in rows or cols[0] in separate or (is_class and cols[0] in self.requests):
                self.problem(cols[0], "Trùng mã trong tệp, kể cả lớp đã khóa hoặc bản ghi cũ")
            else:
                if is_class:
                    if normalize_class(cols):
                        self.locked_by_status.add(cols[0])
                        marked = True
                    if not marked and not cols[2] and cols[6] == "Cần gia sư":
                        self.requests[cols[0]] = cols
                        continue
                    if cols[6] != "Đang mở":
                        self.problem(cols[0], "Trạng thái lớp không hợp lệ")
                        continue
                target = separate if marked else rows
                target[cols[0]] = cols
        return rows, separate

    def run(self):
        self.check_storage()
        students, deleted_students = self.load("student.txt", {"": ((14, 15, 16, 17), STUDENT_ID)})
        tutors, deleted_tutors = self.load("tutor.txt", {"": ((15, 16), TUTOR_ID)})
        classes, locked_classes = self.load("class.txt", {"": ((10, 11, 12, 13, 14), CLASS_ID)})
        ledger, deleted_contracts = self.load("contracts.txt", {
            "C": ((8, 9), r"CT[CST][0-9]{1,16}"), "P": ((5, 8), r"PAY[0-9]{1,16}")})
        availability, needs, grades, fees = {}, {}, {}, {}
        locked_students = set()
        grade_years = {}
        contacts = {}
        # Hồ sơ đã xóa ở phiên bản cũ vẫn có thể được tham chiếu bởi lớp đã khóa.
        for key, row in {**students, **tutors, **deleted_students, **deleted_tutors}.items():
            student = key in students or key in deleted_students
            removed = key in deleted_students or key in deleted_tutors
            needs[key] = subjects(row[7 if student else 6])
            if not needs[key] or row[13] not in {"true", "false"}:
                self.problem(key, "Thiếu môn hoặc sai trạng thái hồ sơ")
            if not row[1] or not re.fullmatch("0[0-9]{8,10}", re.sub(r"[ .-]", "", row[2])):
                self.problem(key, "Tên hoặc số điện thoại không hợp lệ")
            if self.demo and not removed:
                for label, value in zip(("Họ tên", "Điện thoại", "Địa chỉ"), row[1:4]):
                    token = (label, value.casefold())
                    if not value or contacts.setdefault(token, key) != key:
                        self.problem(key, f"{label} trống hoặc trùng với {contacts.get(token, '')}")
            if student:
                if row[6] not in GRADES:
                    self.problem(key, "Khối học sinh phải từ 1 đến 12")
                elif not removed and any(not fits_grade(subject, row[6]) for subject in needs[key]):
                    self.problem(key, f"Môn đăng ký chưa phù hợp khối {row[6]}", warning=not self.demo)
                has_area = len(row) > 14 and row[14].startswith("area=")
                misplaced_flag = len(row) == 15 and row[14].startswith(("locked=", "gradeYear="))
                if not has_area and (len(row) > 15 or misplaced_flag):
                    self.problem(key, "Cờ khóa và mốc năm học phải đứng sau cột area=")
                # Sau khu vực có thể có cờ khóa, rồi đến mốc năm học của khối hiện tại.
                extra = row[15:]
                if extra and extra[0].startswith("locked="):
                    flag = extra.pop(0)
                    if flag not in {"locked=true", "locked=false"}:
                        self.problem(key, "Cờ khóa học sinh không hợp lệ")
                    elif flag == "locked=true" and not removed:
                        locked_students.add(key)
                if extra:
                    year = re.fullmatch(r"gradeYear=([0-9]{4})", extra[0])
                    if len(extra) != 1 or not year or int(year[1]) < 1900:
                        self.problem(key, "Mốc năm học phải có dạng gradeYear=YYYY từ 1900 đến 9999")
                    elif not removed:
                        grade_years[key] = int(year[1])
                        if grade_years[key] > self.school_year:
                            self.problem(key, f"Mốc năm học {year[1]} sau năm học hiện tại {self.school_year}",
                                         warning=not self.demo)
                        elif grade_years[key] < self.school_year and row[6] in GRADES:
                            target = min(12, int(row[6]) + self.school_year - grade_years[key])
                            self.problem(key, f"Cần cập nhật mốc {year[1]} lên {self.school_year}, khối dự kiến {target}",
                                         warning=not self.demo)
                areas = row[14][5:] if has_area else ""
            else:
                raw = row[15][7:] if len(row) == 16 and row[15].startswith("grades=") else ""
                grades[key] = {g.strip() for g in raw.split(",") if g.strip()}
                if not grades[key] <= GRADES:
                    self.problem(key, "Khối dạy không hợp lệ")
                elif not removed and not grades[key]:
                    self.problem(key, "Thiếu khối dạy, chưa thể ghép lớp mới", warning=not self.demo)
                elif not removed and any(not any(fits_grade(subject, grade) for grade in grades[key])
                                         for subject in needs[key]):
                    self.problem(key, "Có môn dạy chưa phù hợp với khối đăng ký", warning=not self.demo)
                areas = row[12]
            if areas and any(re.sub(r"^(quan|huyen dao|huyen) ", "", normalize(a)) not in AREAS
                             for a in (areas.split(",") if not student else [areas])):
                self.problem(key, "Khu vực không hợp lệ")
            try:
                availability[key] = schedule_windows(row[8 if student else 11], student)
                if not removed:
                    durations = [end - start for windows in availability[key].values() for start, end, _ in windows]
                    usable = sum(duration >= MIN_LESSON_MINUTES for duration in durations)
                    if usable < len(durations):
                        self.problem(key, f"{len(durations) - usable} khung rảnh dưới {MIN_LESSON_MINUTES} phút",
                                     warning=not self.demo)
                    minimum = 2 * len(needs[key])
                    if student and usable < minimum:
                        self.problem(key, f"Có {usable}/{minimum} khung rảnh đủ thời lượng theo quy tắc tạo hồ sơ mới (2 khung/môn)",
                                     warning=not self.demo)
                    if not student and row[13] == "true" and not durations:
                        self.problem(key, "Gia sư đang nhận lớp nhưng chưa có lịch rảnh", warning=not self.demo)
                fees[key] = number(row[11 if student else 10])
                birth = parse_date(row[5])
                if not student:
                    experience = number(row[8])
                    if experience > 1000 or number(row[14]) > 1000000:
                        self.problem(key, "Số năm kinh nghiệm hoặc số học sinh vượt giới hạn lưu trữ")
                if removed:
                    continue
                today = self.today
                age = today.year - birth.year - ((today.month, today.day) < (birth.month, birth.day))
                if self.demo and student and row[6] in GRADES:
                    if birth.year != today.year - 5 - int(row[6]):
                        self.problem(key, "Năm sinh không khớp khối của năm học 2026–2027")
                if not student and experience > age - 15:
                    self.problem(key, "Số năm kinh nghiệm vượt quá tuổi có thể đi dạy", warning=not self.demo)
                low, high = (5, 25) if student else (16, 70)
                if not low <= age <= high:
                    self.problem(key, "Tuổi ngoài khoảng cho phép khi nhập hồ sơ", warning=True)
            except ValueError as e:
                self.problem(key, str(e))

        missing_year = students.keys() - grade_years.keys()
        if missing_year:
            print(f"{len(missing_year)} hồ sơ chưa có mốc năm học hợp lệ · Khi đặt mốc đầu tiên, giữ nguyên khối")
        self.check_requests(students, needs)
        booked = defaultdict(lambda: defaultdict(list))
        enrolled, roster = defaultdict(set), defaultdict(set)
        assigned, pairs = defaultdict(set), defaultdict(set)
        for key, row in {**classes, **locked_classes}.items():
            _, sid, tid, title, hours, start, _, cost, created, updated, grade, exception, consent = row[:13]
            previous_grade = len(row) == 14 and row[13] == "previousGrade=true"
            if len(row) == 14 and not previous_grade:
                self.problem(key, "Cờ giữ khối cũ phải là previousGrade=true")
            locked = key in locked_classes
            if not re.fullmatch(STUDENT_ID, sid) or not re.fullmatch(TUTOR_ID, tid):
                self.problem(key, "Sai định dạng mã học sinh hoặc gia sư")
            if locked and ((sid not in students and sid not in deleted_students) or
                           (tid not in tutors and tid not in deleted_tutors)):
                self.problem(key, "Lớp đã khóa thiếu hồ sơ học sinh hoặc gia sư để mở khóa")
            if not locked and (sid not in students or tid not in tutors):
                self.problem(key, "Không tìm thấy học sinh hoặc gia sư")
                continue
            if exception not in {"", "legacy", "confirmed"} or consent not in {"", "confirmed"}:
                self.problem(key, "Cờ lịch sử không hợp lệ")
            try:
                if parse_date(created) > parse_date(updated):
                    self.problem(key, "Ngày sửa trước ngày tạo")
                started = parse_date(start)
                slots = schedule(hours)
                weekday = WEEKDAYS[started.weekday()]
                if not locked:
                    if not slots:
                        self.problem(key, "Lớp đang mở chưa có lịch học", warning=not self.demo)
                    elif any(end - begin < MIN_LESSON_MINUTES for begin, end, _ in slots.values()):
                        self.problem(key, f"Lớp cũ có buổi học dưới {MIN_LESSON_MINUTES} phút", warning=not self.demo)
                    if not self.demo and started > self.today and weekday not in slots:
                        self.problem(key, f"Lịch thiếu buổi đầu ngày {start} ({weekday.upper()})", warning=True)
                if self.demo:
                    if not parse_date(created) <= started <= parse_date(updated) <= self.today:
                        self.problem(key, "Ngày tạo, bắt đầu và cập nhật lớp không đúng thứ tự")
                    if weekday not in slots or any(not timed for _, _, timed in slots.values()):
                        self.problem(key, "Lịch thiếu giờ hoặc ngày đầu không khớp lịch học")
                    # Lớp hè từ tháng 6 chuẩn bị cho khối mới bắt đầu vào tháng 9.
                    if sid in students and students[sid][6] in GRADES:
                        expected = int(students[sid][6]) - (started.month <= 5)
                        if started.year != 2026 or grade != str(expected):
                            self.problem(key, "Khối học không khớp thời điểm khai giảng")
                rate = number(cost)
            except ValueError as e:
                self.problem(key, str(e))
                continue
            if not rate:
                self.problem(key, "Lớp đã ghép phải có học phí dương")
            taught, title_grades = class_subjects(title)
            if not grade and not locked and students[sid][6] in GRADES:
                grade = students[sid][6]
                self.problem(key, f"Lớp cũ chưa ghi khối, dùng khối {grade} của {sid}", warning=not self.demo)
            if not taught or (grade and grade not in GRADES) or any(g != grade for g in title_grades):
                self.problem(key, "Tên lớp thiếu môn hoặc sai khối")
            elif len(taught) != title.count(",") + 1:
                self.problem(key, "Tên lớp có môn trống hoặc lặp lại", warning=not self.demo)
            elif not locked and any(not fits_grade(subject, grade) for subject in taught):
                self.problem(key, f"Môn của lớp chưa phù hợp khối {grade}", warning=not self.demo)
            if self.demo:
                if tid not in tutors or not taught <= needs[tid] or grade not in grades[tid] or rate != fees.get(tid):
                    self.problem(key, "Môn, khối hoặc học phí không khớp gia sư mẫu")
            if locked:
                continue  # Giữ thông tin lớp cũ, không chiếm giờ, môn hoặc chỗ của gia sư.
            student_grade = students[sid][6]
            grade_matches = grade == student_grade
            if previous_grade:
                grade_matches = (sid in grade_years and grade in GRADES and
                                 student_grade in GRADES and int(grade) < int(student_grade))
            if not grade_matches:
                self.problem(key, f"Khối không khớp {sid}")
            # Lớp mở lại giữ thỏa thuận ban đầu. Các khác biệt với điều kiện ghép mới
            # vẫn được liệt kê để đối chiếu, còn bộ mẫu phải đáp ứng đủ điều kiện.
            if not taught <= needs[sid]:
                self.problem(key, f"Môn không khớp đăng ký hiện tại của {sid}", warning=not self.demo)
            if fees.get(sid) and rate > fees[sid]:
                self.problem(key, f"Vượt ngân sách {sid}", warning=not self.demo)
            for person in (sid, tid):
                for day, (begin, end, timed) in slots.items():
                    windows = availability.get(person, {}).get(day, [])
                    fits = any(begin >= window[0] and end <= window[1] for window in windows) if timed else bool(windows)
                    if not windows or not fits:
                        self.problem(key, f"Ngoài lịch rảnh {person} ({day.upper()})", warning=not self.demo)
                    elif not timed and all(window[2] for window in windows):
                        self.problem(key, f"Chưa ghi giờ cụ thể ({day.upper()})", warning=True)
                    for a, b, other in booked[person][day]:
                        if begin < b and a < end:
                            self.conflict(key, other, f"Trùng lịch của {person}")
                    booked[person][day].append((begin, end, key))
            if not taught <= needs[tid]:
                self.problem(key, f"Gia sư {tid} không dạy đủ môn", warning=not self.demo)
            if grade in GRADES and grade not in grades[tid]:
                self.problem(key, f"Gia sư {tid} không đăng ký khối {grade}", warning=not self.demo)
            for other in pairs[sid, tid]:
                self.conflict(key, other, "Trùng cặp học sinh và gia sư")
            pairs[sid, tid].add(key)
            for subject in taught:
                for previous in assigned[sid, subject]:
                    self.conflict(key, previous, "Trùng môn đã ghép")
                assigned[sid, subject].add(key)
            enrolled[sid].update(taught)
            roster[tid].add(sid)

        full = available = no_schedule = 0
        for sid, s in students.items():
            covered = sid not in locked_students and bool(needs[sid]) and needs[sid] <= enrolled[sid]
            full += covered
            if (s[13] == "true") != covered:
                self.problem(sid, f"Trạng thái ghép đủ môn phải là {str(covered).lower()}")
            if sid not in locked_students and not covered and not free_days(
                    availability.get(sid, {}), booked[sid]):
                no_schedule += 1
        for tid, t in tutors.items():
            count = len(roster[tid])
            if t[14] != str(count):
                self.problem(tid, f"Sĩ số đã lưu khác số học sinh thực tế {count}")
            if count > CAPACITY:
                self.problem(tid, f"Số học sinh thực tế {count}, giới hạn ghép mới {CAPACITY}", warning=not self.demo)
                self.conflicting_classes.update(k for k, row in classes.items() if row[2] == tid)
            valid_grades = grades[tid] <= GRADES and any(
                fits_grade(subject, grade) for grade in grades[tid] for subject in needs[tid])
            if t[13] == "true" and count < CAPACITY and fees.get(tid) and valid_grades:
                free = free_days(availability.get(tid, {}), booked[tid])
                available += free > 0
        waiting = len(students) - full - len(locked_students) - no_schedule
        print(f"{len(students)} học sinh · Đã ghép đủ {full} · Cần ghép {waiting} · "
              f"Hết lịch rảnh {no_schedule} · Đã khóa {len(locked_students)}")
        locked = sum(row[13] == "false" for row in tutors.values())
        print(f"{len(tutors)} gia sư · Sẵn sàng {available} · Đã khóa {locked}")
        print(f"Tổng lớp {len(classes) + len(locked_classes)} · Đang mở {len(classes)} · Đã khóa {len(locked_classes)}")
        if self.locked_by_status:
            print(f"Đã tính {len(self.locked_by_status)} lớp có trạng thái cũ vào nhóm đã khóa")
        if self.conflicting_classes:
            print(f"{len(self.conflicting_classes)} lớp đang xung đột · " + ", ".join(sorted(self.conflicting_classes)))
        if self.demo:
            if len(classes) != 48 or len(locked_classes) != 48:
                self.problem("class.txt", "Bộ mẫu cần 48 lớp đang mở và 48 lớp đã khóa")
            for profiles, expected in ((students, 18), (tutors, 6)):
                counts = Counter(subject for key in profiles for subject in needs[key])
                if len(counts) != 6 or any(value != expected for value in counts.values()):
                    self.problem("Môn học", f"Cần 6 môn với {expected} hồ sơ mỗi môn")
            eligible = {sid: row for sid, row in students.items() if sid not in locked_students}
            self.check_candidates(eligible, tutors, enrolled, roster, needs, grades, fees, availability, booked)
        self.check_ledger(ledger, deleted_contracts, students, tutors, classes, locked_classes)
        if deleted_students or deleted_tutors or deleted_contracts:
            print(f"Bản ghi đã xóa ở phiên bản cũ · {len(deleted_students)} học sinh · "
                  f"{len(deleted_tutors)} gia sư · {len(deleted_contracts)} hợp đồng")

        for message in sorted(self.warnings):
            print(f"[WARN] {message}")
        for message in sorted(self.errors):
            print(f"[ERROR] {message}")
        print(f"{len(self.errors)} lỗi · {len(self.warnings)} cảnh báo")
        return int(bool(self.errors))

    def check_candidates(self, students, tutors, enrolled, roster, needs, grades, fees, availability, booked):
        """Mỗi học sinh mẫu chưa ghép đủ phải tìm được ít nhất một gia sư."""
        for sid, profile in students.items():
            missing = needs[sid] - enrolled[sid]
            if not missing:
                continue
            for tid, tutor in tutors.items():
                if tutor[13] != "true" or sid in roster[tid] or len(roster[tid]) >= CAPACITY:
                    continue
                if (profile[6] not in grades[tid] or not missing <= needs[tid] or
                        not all(fits_grade(subject, profile[6]) for subject in missing)):
                    continue
                if not fees.get(tid) or (fees.get(sid) and fees[tid] > fees[sid]):
                    continue
                shared, occupied = {}, {}
                for day, student_windows in availability.get(sid, {}).items():
                    for student_window in student_windows:
                        for tutor_window in availability.get(tid, {}).get(day, []):
                            start = max(student_window[0], tutor_window[0])
                            end = min(student_window[1], tutor_window[1])
                            if start < end:
                                shared.setdefault(day, []).append((start, end, True))
                                occupied[day] = booked[sid][day] + booked[tid][day]
                if free_days(shared, occupied):
                    break
            else:
                self.problem(sid, "Không có gia sư phù hợp với các môn còn thiếu")

    def check_ledger(self, ledger, deleted, students, tutors, classes, locked_classes):
        all_classes = {**classes, **locked_classes}
        links = {"STUDENT": ("CTS", STUDENT_ID, students), "TUTOR": ("CTT", TUTOR_ID, tutors),
                 "CLASS": ("CTC", CLASS_ID, all_classes)}
        linked_classes, issued, commissions = {}, {}, {}
        class_numbers, archived_classes, updated_fees = {}, set(), {}
        # Một phiếu đã hủy vẫn là lịch sử thu, nên hợp đồng giữ nguyên phí cũ.
        payment_history = {row[1] for key, row in ledger.items() if key.startswith("PAY")}
        in_force = set()
        paid = Counter()
        # Kiểm tra cả lớp chưa có hợp đồng vì ứng dụng sẽ cấp mã khi đồng bộ.
        reserved = {}
        for ref in all_classes:
            digits = ref[2:].lstrip("0")
            if not digits or len(ref[2:]) > 16:
                self.problem(ref, "Số lớp không hợp lệ để cấp mã hợp đồng")
            elif digits in reserved:
                self.problem(ref, f"Trùng số hợp đồng CTC{digits} với lớp {reserved[digits]}")
            reserved[digits] = ref
        for key, row in {**ledger, **deleted}.items():
            if key.startswith("PAY"):
                continue
            _, kind, ref, day, hourly, fee, active, _ = row[:8]
            if len(row) == 9 and (kind != "CLASS" or active != "0" or row[8] not in {"CLASS", "MANUAL"}):
                self.problem(key, "Cờ hủy CLASS hoặc MANUAL chỉ áp dụng cho hợp đồng lớp đã hủy")
            if kind not in links:
                self.problem(key, "Loại hợp đồng không hợp lệ")
                continue
            prefix, ref_pattern, records = links[kind]
            if not key.startswith(prefix) or not re.fullmatch(ref_pattern, ref):
                self.problem(key, "Mã hợp đồng hoặc mã liên kết không đúng loại")
                continue
            if kind == "CLASS":
                digits = ref[2:].lstrip("0")
                expected = f"CTC{digits}"
                if not digits or len(ref[2:]) > 16:
                    self.problem(key, f"Số lớp không hợp lệ trong mã {ref}")
                elif expected in class_numbers:
                    self.problem(key, f"Trùng mã sau đồng bộ {expected} với {class_numbers[expected]}, sổ chỉ được đọc")
                elif digits in reserved and reserved[digits] != ref:
                    self.problem(key, f"Mã sau đồng bộ {expected} đã dành cho {reserved[digits]}")
                elif key != expected:
                    self.problem(key, f"Lớp {ref} cần đổi mã hợp đồng thành {expected}", warning=not self.demo)
                class_numbers[expected] = key
            if active not in {"0", "1"} or int(key[3:]) == 0:
                self.problem(key, "Trạng thái hoặc mã hợp đồng không hợp lệ")
            try:
                issued_on = parse_date(day)
                commission = number(fee, 18)
                rate = number(hourly, 18)
                # Hợp đồng cũ được lấy lại khi đồng bộ cũng phải khớp lớp gốc.
                if kind == "CLASS" and ref in all_classes:
                    cls = all_classes[ref]
                    if not cls[2] or rate != number(cls[7]):
                        self.problem(key, f"Lớp {ref} thiếu gia sư hoặc học phí không khớp")
                    if self.demo and commission != 2 * rate:
                        self.problem(key, "Phí dịch vụ mẫu phải bằng hai lần học phí theo giờ")
                    if commission != 2 * rate and key not in payment_history:
                        updated_fees[key] = 2 * rate
                    if issued_on < parse_date(cls[8]):
                        self.problem(key, f"Ngày lập trước ngày tạo lớp {ref}",
                                     warning=not self.demo and key not in deleted)
                if key in deleted:
                    if kind == "CLASS":
                        archived_classes.add(ref)
                        if ref in all_classes and issued_on > self.today:
                            self.problem(key, "Không thể khôi phục hợp đồng lớp có ngày lập ở tương lai")
                    continue
                if ref not in records:
                    self.problem(key, f"Không tìm thấy {ref} trong dữ liệu đang dùng")
                    continue
                issued[key] = issued_on
                commissions[key] = commission
                if issued[key] > self.today:
                    self.problem(key, "Ngày lập hợp đồng ở tương lai", warning=not self.demo)
                if kind == "CLASS":
                    # Đối chiếu theo lớp, kể cả hợp đồng cũ mang cờ MANUAL hoặc chưa có cờ.
                    if ref in locked_classes and active == "1" and ref not in self.locked_by_status:
                        self.problem(key, f"Hợp đồng còn hiệu lực dù lớp {ref} đã khóa", warning=not self.demo)
                    if ref in classes and active == "0":
                        self.problem(key, f"Cần mở lại hợp đồng theo lớp {ref} chưa khóa", warning=not self.demo)
                    active = "1" if ref in classes else "0"
                    if ref in linked_classes:
                        self.problem(key, f"Lớp đã có hợp đồng {linked_classes[ref]}")
                    linked_classes[ref] = key
                if active == "1":
                    in_force.add(key)
            except ValueError as e:
                self.problem(key, str(e))
        missing = classes.keys() - linked_classes.keys()
        missing_locked = locked_classes.keys() - linked_classes.keys()
        to_create = (missing | missing_locked) - archived_classes
        for ref in sorted(to_create):
            if ref in self.conflicting_classes:
                self.problem(ref, "Chưa thể lập hợp đồng mới vì lớp đang xung đột")
            try:
                if parse_date(all_classes[ref][8]) > self.today:
                    self.problem(ref, "Không thể lập hợp đồng cho lớp có ngày tạo ở tương lai")
            except ValueError:
                self.problem(ref, "Thiếu ngày tạo lớp hợp lệ để lập hợp đồng")
        if missing or missing_locked:
            self.problem("contracts.txt", f"Cần lập {len(to_create)} và khôi phục "
                         f"{len(missing) + len(missing_locked) - len(to_create)} hợp đồng lớp",
                         warning=not self.demo)
        voided = 0
        for key, row in ledger.items():
            if not key.startswith("PAY"):
                continue
            _, contract, day, amount, _ = row[:5]
            if contract in deleted:
                self.problem(key, f"Hợp đồng {contract} có phiếu thu nên không thể mang dấu DELETED")
                continue
            if contract not in issued:
                self.problem(key, "Không tìm thấy hợp đồng hợp lệ")
                continue
            try:
                paid_on = parse_date(day)
                if paid_on > self.today:
                    self.problem(key, "Ngày thanh toán ở tương lai", warning=not self.demo)
                amount = number(amount, 18)
                if not amount or int(key[3:]) == 0:
                    self.problem(key, "Mã thanh toán hoặc số tiền phải dương")
                if len(row) == 8:
                    flag, void_date, reason = row[5:]
                    if flag != "VOID" or not reason.strip():
                        self.problem(key, "Phiếu thu đã hủy cần có cờ VOID và lý do")
                    voided_on = parse_date(void_date)
                    if voided_on < paid_on:
                        self.problem(key, "Ngày hủy phiếu trước ngày thu")
                    if voided_on > self.today:
                        self.problem(key, "Ngày hủy phiếu ở tương lai", warning=not self.demo)
                    voided += 1
                    continue
                if paid_on < issued[contract]:
                    self.problem(key, f"Thanh toán trước khi lập {contract}")
                paid[contract] += amount
            except ValueError as e:
                self.problem(key, str(e))
        for key, fee in commissions.items():
            if paid[key] > fee:
                self.problem(key, "Tổng thanh toán vượt phí dịch vụ")
        # Lịch sử thu tiền của hợp đồng đã hủy vẫn thuộc doanh thu.
        revenue = sum(paid.values())
        if revenue > 2**63 - 1:
            self.problem("contracts.txt", "Doanh thu vượt giới hạn lưu trữ")
        if self.errors:
            print("Chưa thể xác nhận doanh thu và công nợ sau đối chiếu. Hãy kiểm tra các lỗi bên dưới.")
            return
        stored_active = {key for key in issued if ledger[key][6] == "1"}
        if stored_active != in_force or updated_fees or missing or missing_locked:
            before = sum(commissions[k] - paid[k] for k in stored_active)
            print(f"Trên tệp · Có hiệu lực {len(stored_active)} · Đã hủy {len(issued) - len(stored_active)} · "
                  f"còn phải thu {before} đ")
            if canceled := stored_active - in_force:
                print(f"Khi mở dữ liệu · Tự hủy {len(canceled)} hợp đồng của các lớp đã khóa")
            if restored := in_force - stored_active:
                print(f"Khi mở dữ liệu · Tự khôi phục {len(restored)} hợp đồng của các lớp đang mở")
            if updated_fees:
                print(f"Khi mở dữ liệu · Tính lại phí dịch vụ cho {len(updated_fees)} hợp đồng lớp chưa từng thu tiền")
        # Lớp đã khóa có phí nhưng không có công nợ. Hợp đồng khôi phục chưa từng có phiếu thu.
        commissions.update(updated_fees)
        due = sum(commissions[k] - paid[k] for k in in_force)
        due += sum(2 * number(classes[ref][7]) for ref in missing)
        if due > 2**63 - 1:
            self.problem("contracts.txt", "Tổng công nợ vượt giới hạn hiển thị của ứng dụng", warning=True)
        active = len(in_force) + len(missing)
        total = len(issued) + len(missing) + len(missing_locked)
        print(f"{total} hợp đồng sau đối chiếu · Có hiệu lực {active} · Đã hủy {total - active}")
        print(f"{sum(k.startswith('PAY') for k in ledger)} phiếu thu · Đã hủy {voided} · "
              f"đã thu {revenue} đ · còn phải thu {due} đ")


if __name__ == "__main__":
    sys.stdout.reconfigure(encoding="utf-8")
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("data", nargs="?", type=Path)
    parser.add_argument("--demo", action="store_true", help="Kiểm tra thêm các quy ước của bộ mô phỏng năm 2026")
    args = parser.parse_args()
    folder = Path(__file__).resolve().parents[1] / "data"
    if args.demo:
        folder = folder / "demo"
    sys.exit(Audit(args.data or folder, args.demo).run())
