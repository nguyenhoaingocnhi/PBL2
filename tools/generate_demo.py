#!/usr/bin/env python3
"""Tạo bốn tệp mô phỏng của trung tâm tại data/demo, tính đến 17/12/2026."""

from dataclasses import dataclass, field
from datetime import date, timedelta
from pathlib import Path
from random import Random


OUTPUT = Path(__file__).resolve().parents[1] / "data" / "demo"
STREETS = {
    "Hải Châu": ("Đống Đa", "Trần Phú", "Hoàng Diệu"),
    "Thanh Khê": ("Hà Huy Tập", "Điện Biên Phủ", "Huỳnh Ngọc Huệ"),
    "Liên Chiểu": ("Nguyễn Lương Bằng", "Âu Cơ", "Tôn Đức Thắng"),
    "Hòa Vang": ("ĐT 602, Hòa Sơn", "Quốc lộ 14B, Hòa Phong", "ĐT 605, Hòa Châu"),
    "Cẩm Lệ": ("Ông Ích Đường", "Cách Mạng Tháng Tám", "Thăng Long"),
    "Ngũ Hành Sơn": ("Lê Văn Hiến", "Ngũ Hành Sơn", "Châu Thị Vĩnh Tế"),
    "Sơn Trà": ("Ngô Quyền", "Trần Hưng Đạo", "Nguyễn Văn Thoại"),
}
AREAS = list(STREETS)
DAYS = ("T2", "T3", "T4", "T5", "T6", "T7", "CN")
SUBJECTS = ("Tiếng Việt", "Toán", "Tiếng Anh", "Ngữ văn", "Vật lý", "Tin học")
VI, MATH, EN, LIT, PHYS, IT = range(6)
RELATED = (MATH, VI, LIT, EN, IT, PHYS)
# Bốn lớp mỗi khối trong từng nhóm đang mở và đã khóa.
BY_GRADE = (
    [(VI, VI, MATH, EN)] * 2 + [(VI, MATH, EN, IT)] * 2 + [(VI, VI, MATH, IT)]
    + [(LIT, PHYS, MATH, EN)] + [(LIT, PHYS, MATH, IT)] * 2
    + [(LIT, PHYS, EN, IT)] * 3 + [(LIT, LIT, PHYS, PHYS)]
)
# Mỗi cặp là số lớp đã khóa và số lớp còn mở, xếp từ tháng 1 đến tháng 12.
MONTHS = [(7, 0), (8, 0), (8, 0), (7, 0), (7, 0), (3, 6),
          (4, 5), (4, 4), (0, 8), (0, 9), (0, 7), (0, 9)]


def row(*values):
    return "|".join(map(str, values))


def day(value):
    return value.strftime("%d/%m/%Y")


def timetable(hours):
    return ",".join(
        f"{DAYS[i]} {slot}"
        for i in sorted(hours)
        for slot in (hours[i] if isinstance(hours[i], list) else [hours[i]])
    )


def clock_minutes(value):
    hour, minute = map(int, value.split(":"))
    return hour * 60 + minute


def overlaps(first, second):
    return clock_minutes(first[0]) < clock_minutes(second[1]) and \
        clock_minutes(second[0]) < clock_minutes(first[1])


def subject_names(courses):
    return ",".join(SUBJECTS[i] for i in courses)


def people(rng):
    surnames = "Nguyễn Trần Lê Phạm Võ Huỳnh Đặng Bùi Hồ Đỗ Phan Dương".split()
    girls = ("Thùy Linh", "Bảo Ngọc", "Hà My", "Minh Thư", "Thanh Hà", "Ngọc Hân", "Mai Chi",
             "Quỳnh Anh", "Khánh Ly", "Phương Thảo", "Hoài An", "Gia Hân", "Thùy Trang",
             "Diệu Linh", "Hồng Nhung", "Minh Châu", "Bảo Trâm", "Thanh Vy", "Yến Nhi")
    boys = ("Đức Minh", "Gia Huy", "Quốc Bảo", "Duy Khánh", "Tuấn Anh", "Nhật Nam", "Hoàng Phúc",
            "Anh Khoa", "Đăng Khang", "Minh Quân", "Khắc Duy", "Hữu Đạt", "Thanh Sơn",
            "Gia Bảo", "Văn Tuấn", "Minh Nhật", "Đình Long", "Quang Hải", "Bảo An")
    names = [(gender, f"{surname} {name}") for surname in surnames
             for gender, group in (("Nữ", girls), ("Nam", boys)) for name in group]
    rng.shuffle(names)
    numbers = rng.sample(range(1000000, 10000000), len(names))
    addresses = set()

    def person(key, area, birth_year):
        gender, name = names.pop()
        phone = rng.choice(("090", "093", "091", "098", "097", "086")) + str(numbers.pop())
        address = f"{rng.randint(8, 215)} {rng.choice(STREETS[area])}"
        while address in addresses:
            address = f"{rng.randint(8, 215)} {rng.choice(STREETS[area])}"
        addresses.add(address)
        dob = date(birth_year, rng.randint(1, 12), rng.randint(1, 28))
        return key, name, phone, address, gender, day(dob)

    return person


@dataclass
class Teacher:
    key: str
    courses: tuple
    grades: range
    areas: list
    hours: dict
    rate: int
    accepting: bool
    busy: set = field(default_factory=set)
    current: int = 0

    def supports(self, grade, courses):
        return grade in self.grades and set(courses) <= set(self.courses)

    def profile(self, rng, person):
        years = rng.randint(1, 15)
        degree = rng.choice(("Đại học", "Thạc sĩ", "ĐH Sư phạm Đà Nẵng"))
        birth_year = 2026 - years - rng.randint(23, 27)
        return row(*person(self.key, self.areas[0], birth_year), subject_names(self.courses),
                   degree, years, "", self.rate, timetable(self.hours), ",".join(self.areas),
                   str(self.accepting).lower(), self.current, "grades=" + ",".join(map(str, self.grades)))


def make_teachers(rng):
    teachers = []
    for subject in range(len(SUBJECTS)):
        for group in range(4):
            # Hai người trong mỗi nhóm môn vẫn nhận thêm lớp.
            courses = (subject, RELATED[subject]) if group % 2 else (subject,)
            first = max((1, 1, 1, 6, 6, 3)[s] for s in courses)
            last = 5 if VI in courses else 12
            area = (subject * 2 + group) % len(AREAS)
            areas = [AREAS[area], AREAS[(area + 1) % len(AREAS)]]
            hours = {}
            for i in rng.sample(range(7), rng.randint(5, 7)):
                if i < 5:
                    hours[i] = rng.choice(("17:00-21:00", "17:30-21:30", "17:30-21:00"))
                else:
                    hours[i] = rng.choice(("07:30-11:00", "08:00-11:30", "08:00-11:00"))
            rate = rng.randrange(14, 23) * 10000
            teachers.append(Teacher(f"GS{len(teachers)+1:03}", courses, range(first, last + 1),
                                    areas, hours, rate, group < 2))
    return teachers


def requests(rng):
    # Mỗi môn có một học sinh đăng ký thêm môn liên quan trong mỗi nhóm 48 em.
    needs = [(grade, (subject,)) for grade, subjects in enumerate(BY_GRADE, 1) for subject in subjects]
    for subject, related in enumerate(RELATED):
        choices = [i for i, (grade, courses) in enumerate(needs) if courses[0] == subject and
                   ((grade <= 5) if subject in (VI, MATH) else (grade >= 6))]
        index = rng.choice(choices)
        needs[index] = needs[index][0], (subject, related)
    rng.shuffle(needs)
    return needs


def lesson_time(rng, weekday, grade):
    if weekday >= 5:
        return rng.choice(("08:00-09:30", "09:00-10:30", "09:30-11:00"))
    if grade <= 5:
        return rng.choice(("17:30-18:30", "18:00-19:00", "18:00-19:30"))
    return rng.choice(("17:30-19:00", "18:30-20:00", "19:00-20:30", "19:30-21:00"))


def make_students(rng, person, teachers):
    students, opened = [], []
    keys = list(range(1, 97))
    rng.shuffle(keys)
    for matched in (True, False):
        for grade, courses in requests(rng):
            choices = [t for t in teachers if t.supports(grade, courses) and t.hours.keys() - t.busy
                       and (not matched or len(t.busy) < 4) and (matched or t.accepting)]
            teacher = rng.choice(choices)
            days = sorted(teacher.hours.keys() - teacher.busy)
            first = rng.choice(days)
            hours = {first: lesson_time(rng, first, grade)}
            if matched and len(days) >= 3 and (len(courses) == 2 or rng.randrange(5) == 0):
                other = rng.choice([d for d in days if d != first])
                hours[other] = lesson_time(rng, other, grade)
            if matched:
                teacher.busy.update(hours)
                teacher.current += 1

            available = {i: [slot] for i, slot in hours.items()}
            for i in rng.sample(sorted(set(range(7)) - hours.keys()), rng.randint(1, 2)):
                available.setdefault(i, []).append(lesson_time(rng, i, grade))
            windows = (("06:00", "07:30"), ("08:00", "09:30"), ("10:00", "11:30"),
                       ("13:00", "14:30"), ("15:00", "16:30"), ("17:00", "18:30"),
                       ("19:00", "20:30"), ("21:00", "22:30"))
            required = 2 * len(courses)
            for i in range(7):
                for start, end in windows:
                    if sum(len(slots) for slots in available.values()) >= required:
                        break
                    candidate = f"{start}-{end}"
                    if any(overlaps((start, end), tuple(existing.split("-")))
                           for existing in available.get(i, [])):
                        continue
                    available.setdefault(i, []).append(candidate)
                if sum(len(slots) for slots in available.values()) >= required:
                    break
            if sum(len(slots) for slots in available.values()) < required:
                raise RuntimeError("Không đủ khung giờ rảnh để tạo hồ sơ học sinh mẫu")
            for slots in available.values():
                slots.sort(key=lambda slot: clock_minutes(slot.split("-")[0]))
            key = f"SV{keys.pop():03}"
            area = rng.choice(teacher.areas)
            level = rng.choice(("Trung bình", "Khá", "Giỏi", "Khá", "Xuất sắc"))
            budget = teacher.rate + rng.randrange(0, 8) * 10000
            profile = row(*person(key, area, 2021 - grade), grade, subject_names(courses),
                          timetable(available), level, "", budget, "", str(matched).lower(), "area=" + area)
            students.append(profile)
            if matched:
                opened.append((key, teacher, grade, courses, hours))
    return students, opened


def historical_classes(rng, students, opened, teachers):
    # Học sinh đã lên khối mới vào tháng 9. Lớp hè chuẩn bị cho khối sắp học.
    prior = requests(rng)
    prior.sort(key=lambda item: item[0] == 12)
    count = sum(done for done, _ in MONTHS[:5])
    previous = prior[:count]
    summer = prior[count:]
    rng.shuffle(summer)
    students_by_grade = {grade: [] for grade in range(1, 13)}
    for line in students:
        key, _, _, _, _, _, grade, need, *_ = line.split("|")
        students_by_grade[int(grade)].append((key, need))
    current = {key: teacher.key for key, teacher, *_ in opened}
    finished = []
    for index, (grade, courses) in enumerate(previous + summer):
        group = students_by_grade[grade + 1 if index < len(previous) else grade]
        rng.shuffle(group)
        group.sort(key=lambda entry: SUBJECTS[courses[0]] in entry[1])
        key, _ = group.pop()
        choices = [t for t in teachers if t.supports(grade, courses) and t.key != current.get(key)
                   and t.hours.keys() - t.busy]
        rng.shuffle(choices)
        teacher = min(choices, key=lambda t: len(t.busy))
        weekday = rng.choice(sorted(teacher.hours.keys() - teacher.busy))
        teacher.busy.add(weekday)
        finished.append((key, teacher, grade, courses, {weekday: lesson_time(rng, weekday, grade)}))
    return finished


def generate():
    rng = Random(20261203)
    person = people(rng)
    teachers = make_teachers(rng)
    students, opened = make_students(rng, person, teachers)
    finished = historical_classes(rng, students, opened, teachers)
    rng.shuffle(opened)
    classes, contracts, payments = [], [], []
    finished_on = {item[0]: date.max for item in finished}
    for month, (done, active) in enumerate(MONTHS, 1):
        # Ba lớp hè được đặt trước từ tháng 5. Mỗi tháng có đủ ba tiến độ thanh toán.
        statuses = ["full", "partial", "unpaid"]
        if month <= 4:
            entries = [(False, s) for s in statuses + ["cancel"] * (done - 3)]
        else:
            entries = [(False, "cancel")] * done
            if month == 6:
                statuses.extend(("early-full", "early-partial", "early-unpaid"))
            if active:
                entries.extend((True, s) for s in statuses + [""] * (active - len(statuses)))
        rng.shuffle(entries)
        for is_open, state in entries:
            if is_open:
                # Nếu học sinh quay lại, chờ đến khi khóa trước kết thúc.
                cutoff = date(2026, month, 1)
                index = next(i for i, item in enumerate(opened) if finished_on.get(item[0], date.min) < cutoff)
                sid, tutor, grade, courses, hours = opened.pop(index)
            else:
                sid, tutor, grade, courses, hours = finished.pop(0)
            earliest = date(2026, month, rng.randint(1, 8 if month == 12 else 16))
            start = earliest + timedelta(days=min((d - earliest.weekday()) % 7 for d in hours))
            issued = date(2026, 5, rng.randint(23, 28)) if state.startswith("early-") else start
            created = issued - timedelta(days=rng.randint(1, 5))
            updated = start if is_open else start + timedelta(weeks=rng.randint(3, 7))
            if not is_open:
                finished_on[sid] = updated
            cid = f"LH{len(classes)+1:03}"
            lesson = row(cid, sid, tutor.key, f"{grade} - {subject_names(courses)}", timetable(hours),
                         day(start), "Đang mở", tutor.rate, day(created), day(updated), grade, "", "")
            classes.append(lesson if is_open else "LOCKED|" + lesson)
            contract = f"CTC{int(cid[2:])}"
            if not state:
                # Lớp chưa đặt phí vẫn có hợp đồng ngay từ ngày tạo lớp.
                issued, commission, note = created, 0, ""
            else:
                commission = rng.choice((300000, 400000, 450000, 500000, 550000, 600000))
                if state == "cancel":
                    note = rng.choice(("Miễn phí kết nối", "Hủy phí lớp học thử", "Miễn phí theo chương trình hỗ trợ"))
                else:
                    note = "Đăng ký lớp hè" if month in (6, 7, 8) else ""
            # Phiếu thu trước khi khóa lớp vẫn thuộc doanh thu và giữ nguyên mã hợp đồng.
            agreement = row("C", contract, "CLASS", cid, day(issued), tutor.rate, commission, int(is_open), note)
            contracts.append(agreement if is_open else agreement + "|CLASS")
            if state.endswith(("full", "partial")):
                amount = commission if state.endswith("full") else rng.choice((100000, 150000, 200000))
                paid = issued + timedelta(days=rng.randint(0, 3))
                payments.append(row("P", f"PAY{len(payments)+1}", contract, day(paid), amount,
                                    rng.choice(("Chuyển khoản", "Tiền mặt"))))

    assert not opened and not finished
    return {"student.txt": sorted(students), "tutor.txt": [t.profile(rng, person) for t in teachers],
            "class.txt": classes,
            "contracts.txt": ["# TutorFlow contracts and payment history v1", *contracts, *payments]}


if __name__ == "__main__":
    files = generate()
    if OUTPUT.resolve() != OUTPUT:
        raise SystemExit("Thư mục dữ liệu mô phỏng không được trỏ tới đường dẫn khác.")
    OUTPUT.mkdir(exist_ok=True)
    for filename, lines in files.items():
        path = OUTPUT / filename
        if path.is_symlink() or (path.exists() and path.stat().st_nlink > 1):
            raise SystemExit(f"Không ghi đè liên kết {filename}.")
        path.write_bytes(("\n".join(lines) + "\n").encode("utf-8"))
