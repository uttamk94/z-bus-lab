// SPDX-License-Identifier: Apache-2.0

#include <platform/Pool.h>

#include <new>

namespace zb {
namespace {

size_t stride(size_t blkSize)
{
	size_t s = sizeof(Block) + blkSize;
	return (s + 15) & ~static_cast<size_t>(15);
}

} // namespace

void Pool::rel(Block *b)
{
	auto *self = static_cast<Pool *>(b->owner);
	Lock lk(self->m_);

	b->next = self->head_;
	self->head_ = b;
}

void Pool::init(uint8_t *mem, size_t blkSize, size_t cnt)
{
	size_t st = stride(blkSize);

	cnt_ = cnt;
	head_ = nullptr;
	for (size_t i = cnt; i > 0; i--) {
		auto *b = new (mem + (i - 1) * st) Block();
		b->owner = this;
		b->rel = rel;
		b->next = head_;
		head_ = b;
	}
}

Frame Pool::alloc()
{
	Lock lk(m_);
	Frame f{};

	if (head_ == nullptr) {
		return f;
	}
	Block *b = head_;
	head_ = b->next;
	b->next = nullptr;
	b->refs.store(1);
	f.blk = b;
	return f;
}

int Pool::left() const
{
	int n = 0;

	for (Block *b = head_; b != nullptr; b = b->next) {
		n++;
	}
	return n;
}

} // namespace zb
